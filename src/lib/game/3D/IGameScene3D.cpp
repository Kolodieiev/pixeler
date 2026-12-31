#include "IGameScene3D.h"

#ifdef ARDUINO
#include <Arduino.h>
#else
#include <chrono>
#endif

namespace pixeler
{
  static constexpr uint8_t SCENE_3D_TASK_QUEUE_DEPTH{20};
  static constexpr float MAX_DELTA_TIME_SEC{0.1f};
  static constexpr float MIN_DELTA_TIME_SEC{0.0001f};

  static uint32_t sceneNowMicros()
  {
#ifdef ARDUINO
    return static_cast<uint32_t>(micros());
#else
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch())
                                     .count());
#endif
  }

  static bool hasTypeID(uint16_t obj_type, std::span<const uint16_t> type_IDs)
  {
    for (const uint16_t id : type_IDs)
    {
      if (obj_type == id)
        return true;
    }

    return false;
  }

  IGameScene3D::IGameScene3D(DataStream& stored_objs)
      : _stored_objs{stored_objs},
        _task_queue{xQueueCreate(SCENE_3D_TASK_QUEUE_DEPTH, sizeof(std::function<void()>*))}
  {
    if (!_task_queue)
    {
      log_e("Не вдалося створити _task_queue для IGameScene3D");
      esp_restart();
    }

    _owner_task_handle = xTaskGetCurrentTaskHandle();
    _last_frame_us = sceneNowMicros();
#if ENGINE3D_DIAGNOSTICS_ENABLED
    _renderer.setDiagnostics(&_diagnostics);
#endif
  }

  IGameScene3D::~IGameScene3D()
  {
    for (IGameObject3D* obj : _game_objs)
      obj->_parent = nullptr;

    for (IGameObject3D* obj : _game_objs)
      delete obj;

    delete _game_UI;
    delete _game_menu;

    std::function<void()>* task = nullptr;
    while (xQueueReceive(_task_queue, &task, 0) == pdTRUE)
      delete task;

    vQueueDelete(_task_queue);
  }

  void IGameScene3D::update()
  {
    const uint32_t now_us = sceneNowMicros();

    if (_is_paused) [[unlikely]]
    {
      _last_frame_us = now_us;
      if (_game_menu)
        _game_menu->onDraw();

      return;
    }

    const uint32_t elapsed_us = now_us - _last_frame_us;
    _last_frame_us = now_us;
    _delta_time = static_cast<float>(elapsed_us) * 1e-6f;
    if (_delta_time < MIN_DELTA_TIME_SEC)
      _delta_time = MIN_DELTA_TIME_SEC;
    else if (_delta_time > MAX_DELTA_TIME_SEC)
      _delta_time = MAX_DELTA_TIME_SEC;

#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.beginFrame();
    const uint32_t t_update = diagnostic3DMicros();
#endif

    processPostedTasks();

    for (size_t i = 0; i < _game_objs.size();)
    {
      IGameObject3D* obj = _game_objs[i];

      if (!obj->_is_alive)
      {
        if (obj == _main_obj)
          _main_obj = nullptr;

        // Безпечно відкріплюємо дочірні об'єкти перед видаленням батька
        for (IGameObject3D* child : _game_objs)
        {
          if (child->_parent == obj)
          {
            child->_parent = nullptr;
            child->_cached_mat_ver = 0;
            child->_cached_aabb_ver = 0;
          }
        }

        _game_objs[i] = _game_objs.back();
        _game_objs.pop_back();
        delete obj;
        continue;
      }

      ++i;

      obj->__update();

      if (obj->_is_triggered) [[unlikely]]
      {
        obj->_is_triggered = false;
        onTriggered(obj->_trigger_ID);
      }
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.scene_update_us += diagnostic3DMicros() - t_update;
#endif

    onPreRender();
#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_audio = diagnostic3DMicros();
#endif
    _audio3d.update(_camera);
#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.audio_us += diagnostic3DMicros() - t_audio;
    _diagnostics.geometry.sound_sources_active += _audio3d.getActiveCount();
#endif

    _renderer.beginFrame(_camera, _light);

    if (_terrain.getWorldWidth() > 0.0f)
      _renderer.setShadowTerrain(&_terrain);

    if (_renderer.hasShadowCastingLights())
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      const uint32_t t_shadow = diagnostic3DMicros();
#endif
      for (const IGameObject3D* obj : _game_objs)
      {
        if (!obj->_is_alive || !obj->_physics.is_rigid || !obj->_mesh.is_visible)
          continue;

        if (obj->_physics.collider_radius > 0.0f)
        {
          Vec3 c;
          float r = 0.0f;
          obj->getWorldSphere(c, r);
          _renderer.addShadowSphere(c, r, obj->getID());
        }
        else
        {
          _renderer.addShadowBox(obj->getWorldAABB(), obj->getID());
        }
#if ENGINE3D_DIAGNOSTICS_ENABLED
        ++_diagnostics.physics.shadow_casters;
#endif
      }
#if ENGINE3D_DIAGNOSTICS_ENABLED
      _diagnostics.timings.shadow_submit_us += diagnostic3DMicros() - t_shadow;
#endif
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_terrain = diagnostic3DMicros();
#endif
    _terrain.render(_renderer);
#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.terrain_submit_us += diagnostic3DMicros() - t_terrain;
    const uint32_t t_objs = diagnostic3DMicros();
#endif

    for (IGameObject3D* obj : _game_objs)
    {
      if (obj->_is_alive)
        obj->__onDraw();
    }

    onRenderExtra();
#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.objects_submit_us += diagnostic3DMicros() - t_objs;
#endif

    _renderer.endFrame();

    if (_game_UI)
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      const uint32_t t_ui = diagnostic3DMicros();
#endif
      _game_UI->onDraw();
#if ENGINE3D_DIAGNOSTICS_ENABLED
      _diagnostics.timings.ui_us += diagnostic3DMicros() - t_ui;
#endif
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.endFrame(static_cast<uint32_t>(millis()),
                          _renderer.getSramUsageBytes(),
                          _renderer.getPoolUsageBytes(),
                          static_cast<uint32_t>(_game_objs.size()));
#endif
  }

  bool IGameScene3D::post(std::function<void()> task, unsigned long timeout_ms)
  {
    if (!task)
      return false;

    if (xTaskGetCurrentTaskHandle() == _owner_task_handle)
    {
      task();
      return true;
    }

    auto* task_ptr = new std::function<void()>(std::move(task));
    if (xQueueSend(_task_queue, &task_ptr, pdMS_TO_TICKS(timeout_ms)) != pdTRUE)
    {
      delete task_ptr;
      if (timeout_ms > 0)
        log_e("Черга post IGameScene3D переповнена");

      return false;
    }

    return true;
  }

  void IGameScene3D::processPostedTasks()
  {
    std::function<void()>* task = nullptr;
    uint32_t processed_count{0};

    while (xQueueReceive(_task_queue, &task, 0) == pdTRUE)
    {
      (*task)();
      delete task;

      if ((++processed_count & 15) == 0)
        delay(1);
    }
  }

  bool IGameScene3D::isFinished() const
  {
    return _is_finished;
  }

  bool IGameScene3D::isReleased() const
  {
    return _is_released;
  }

  uint16_t IGameScene3D::getNextSceneID() const
  {
    return _next_scene_ID;
  }

  void IGameScene3D::openSceneByID(uint16_t scene_id)
  {
    _next_scene_ID = scene_id;
    _is_released = true;
  }

  size_t IGameScene3D::calcObjectsSize() const
  {
    size_t sum{0};
    for (const IGameObject3D* obj : _game_objs)
      sum += obj->getDataSize();

    return sum;
  }

  void IGameScene3D::serializeObjects(DataStream& ds) const
  {
    for (const IGameObject3D* obj : _game_objs)
      obj->serialize(ds);

    ds.flush();
  }

  const MeshTemplate* IGameScene3D::registerMeshTemplate(uint16_t type_id, MeshTemplate&& tmpl)
  {
    auto [it, inserted] = _mesh_templates.emplace(type_id, std::move(tmpl));
    if (!inserted)
    {
      log_e("Спроба повторної реєстрації MeshTemplate для type_id %u", type_id);
      esp_restart();
    }

    return &it->second;
  }

  const MeshTemplate* IGameScene3D::getMeshTemplate(uint16_t type_id) const
  {
    const auto it = _mesh_templates.find(type_id);
    if (it == _mesh_templates.end())
    {
      log_e("Не зареєстровано MeshTemplate для type_id %u", type_id);
      esp_restart();
    }

    return &it->second;
  }

  const MeshTemplate* IGameScene3D::findMeshTemplate(uint16_t type_id) const
  {
    const auto it = _mesh_templates.find(type_id);
    if (it == _mesh_templates.end())
      return nullptr;

    return &it->second;
  }

  Camera3D& IGameScene3D::getCamera()
  {
    return _camera;
  }

  Light3D& IGameScene3D::getLight()
  {
    return _light;
  }

  Renderer3D& IGameScene3D::getRenderer()
  {
    return _renderer;
  }

  Terrain3D& IGameScene3D::getTerrain()
  {
    return _terrain;
  }

  Audio3D& IGameScene3D::getAudio3D()
  {
    return _audio3d;
  }

  float IGameScene3D::getDeltaTime() const
  {
    return _delta_time;
  }

#if ENGINE3D_DIAGNOSTICS_ENABLED
  Diagnostics3D& IGameScene3D::getDiagnostics()
  {
    return _diagnostics;
  }
#endif

  std::vector<IGameObject3D*> IGameScene3D::getObjByType(std::span<const uint16_t> type_IDs, const IGameObject3D* exclude)
  {
    if (type_IDs.empty())
      return {};

    std::vector<IGameObject3D*> result;

    for (IGameObject3D* obj : _game_objs)
    {
      if (obj->_is_alive && obj != exclude && hasTypeID(obj->_TYPE_ID, type_IDs))
        result.push_back(obj);
    }

    return result;
  }

  std::vector<IGameObject3D*> IGameScene3D::getObjByTypeInBox(std::span<const uint16_t> type_IDs, const AABB& box, const IGameObject3D* exclude)
  {
#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_q = diagnostic3DMicros();
    ++_diagnostics.physics.spatial_queries;
#endif
    if (type_IDs.empty())
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
      return {};
    }

    std::vector<IGameObject3D*> result;

    for (IGameObject3D* obj : _game_objs)
    {
      if (obj->_is_alive && obj != exclude && hasTypeID(obj->_TYPE_ID, type_IDs) && obj->hasIntersectWithBox(box))
        result.push_back(obj);
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
    return result;
  }

  bool IGameScene3D::hasObjByTypeInBox(std::span<const uint16_t> type_IDs, const AABB& box, const IGameObject3D* exclude)
  {
#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_q = diagnostic3DMicros();
    ++_diagnostics.physics.spatial_queries;
#endif
    if (type_IDs.empty())
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
      return false;
    }

    bool found = false;
    for (IGameObject3D* obj : _game_objs)
    {
      if (obj->_is_alive && obj != exclude && hasTypeID(obj->_TYPE_ID, type_IDs) && obj->hasIntersectWithBox(box))
      {
        found = true;
        break;
      }
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
    return found;
  }

  std::vector<IGameObject3D*> IGameScene3D::getObjByTypeInSphere(std::span<const uint16_t> type_IDs, const Vec3& center, float radius, const IGameObject3D* exclude)
  {
#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_q = diagnostic3DMicros();
    ++_diagnostics.physics.spatial_queries;
#endif
    if (type_IDs.empty())
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
      return {};
    }

    std::vector<IGameObject3D*> result;

    for (IGameObject3D* obj : _game_objs)
    {
      if (obj->_is_alive && obj != exclude && hasTypeID(obj->_TYPE_ID, type_IDs) && obj->hasIntersectWithSphere(center, radius))
        result.push_back(obj);
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
    return result;
  }

  bool IGameScene3D::hasObjByTypeInSphere(std::span<const uint16_t> type_IDs, const Vec3& center, float radius, const IGameObject3D* exclude)
  {
#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_q = diagnostic3DMicros();
    ++_diagnostics.physics.spatial_queries;
#endif
    if (type_IDs.empty())
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
      return false;
    }

    bool found = false;
    for (IGameObject3D* obj : _game_objs)
    {
      if (obj->_is_alive && obj != exclude && hasTypeID(obj->_TYPE_ID, type_IDs) && obj->hasIntersectWithSphere(center, radius))
      {
        found = true;
        break;
      }
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
    return found;
  }

  bool IGameScene3D::hasCollisionInBox(const AABB& box, const IGameObject3D* exclude)
  {
#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_q = diagnostic3DMicros();
    ++_diagnostics.physics.spatial_queries;
#endif
    bool found = false;
    for (IGameObject3D* obj : _game_objs)
    {
      if (obj->_is_alive && obj != exclude && obj->hasIntersectWithBox(box, true))
      {
        found = true;
        break;
      }
    }

#if ENGINE3D_DIAGNOSTICS_ENABLED
    _diagnostics.timings.query_us += diagnostic3DMicros() - t_q;
#endif
    return found;
  }

  bool IGameScene3D::raycast(const Vec3& origin,
                             const Vec3& dir,
                             float max_dist,
                             RayHit3D& out_hit,
                             std::span<const uint16_t> type_IDs,
                             bool rigid_only,
                             const IGameObject3D* exclude)
  {
#if ENGINE3D_DIAGNOSTICS_ENABLED
    const uint32_t t_rc = diagnostic3DMicros();
    ++_diagnostics.physics.raycasts;
#endif
    if (max_dist < 0.0f || dir.lengthSq() < 1e-12f)
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      _diagnostics.timings.raycast_us += diagnostic3DMicros() - t_rc;
#endif
      return false;
    }

    const Vec3 inv_dir{
        fabsf(dir.x) >= 1e-8f ? (1.0f / dir.x) : 0.0f,
        fabsf(dir.y) >= 1e-8f ? (1.0f / dir.y) : 0.0f,
        fabsf(dir.z) >= 1e-8f ? (1.0f / dir.z) : 0.0f};

    float best_dist = max_dist;
    IGameObject3D* best_obj = nullptr;

    for (IGameObject3D* obj : _game_objs)
    {
      if (!obj->_is_alive || obj == exclude)
        continue;

      if (rigid_only && !obj->_physics.is_rigid)
        continue;

      if (!type_IDs.empty() && !hasTypeID(obj->_TYPE_ID, type_IDs))
        continue;

      if (obj->_physics.collider_radius > 0.0f)
      {
        Vec3 c;
        float r = 0.0f;
        obj->getWorldSphere(c, r);
        const Vec3 oc = c - origin;
        const float proj = oc.dot(dir);
        if (proj < -r || proj > best_dist + r)
          continue;

        const float r_sq = r * r;
        const float d2 = oc.lengthSq() - proj * proj;
        if (d2 > r_sq)
          continue;

        const float thc = sqrtf(r_sq - d2);
        const float t0 = proj - thc;
        const float t_hit = (t0 >= 0.0f) ? t0 : (proj + thc);
        if (t_hit >= 0.0f && t_hit <= best_dist)
        {
          best_dist = t_hit;
          best_obj = obj;
        }
      }
      else
      {
        float hit_dist = 0.0f;
        if (obj->getWorldAABB().intersectsRayFast(origin, dir, inv_dir, best_dist, hit_dist))
        {
          best_dist = hit_dist;
          best_obj = obj;
        }
      }
    }

    if (!best_obj)
    {
#if ENGINE3D_DIAGNOSTICS_ENABLED
      _diagnostics.timings.raycast_us += diagnostic3DMicros() - t_rc;
#endif
      return false;
    }

    out_hit.obj = best_obj;
    out_hit.distance = best_dist;
    out_hit.point = origin + dir * best_dist;
#if ENGINE3D_DIAGNOSTICS_ENABLED
    ++_diagnostics.physics.raycast_hits;
    _diagnostics.timings.raycast_us += diagnostic3DMicros() - t_rc;
#endif
    return true;
  }

  void IGameScene3D::addObject(IGameObject3D& obj)
  {
    _game_objs.emplace_back(&obj);
  }

  void IGameScene3D::onTriggered(uint16_t trigg_id)
  {
    log_i("Викликано 3D-тригер: %u", trigg_id);
  }

  void IGameScene3D::onPreRender()
  {
  }

  void IGameScene3D::onRenderExtra()
  {
  }
}  // namespace pixeler
