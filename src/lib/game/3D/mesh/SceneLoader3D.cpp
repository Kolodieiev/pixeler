#include "SceneLoader3D.h"

#include <cstdlib>
#include <cstring>

#include "MeshLoader3D.h"
#include "defines.h"
#include "manager/FileManager.h"
#include "manager/ResManager.h"
#include "manager/res/AudioResource.h"
#include "manager/res/ImageResource.h"

namespace pixeler
{
  static constexpr uint16_t INVALID_ASSET_IDX{0xFFFF};
  static constexpr uint8_t FLAG_IS_RIGID{1u << 0};
  static constexpr uint8_t FLAG_DOUBLE_SIDED{1u << 1};
  static constexpr uint8_t FLAG_TRANSPARENT{1u << 2};
  static constexpr uint8_t FLAG_TRANSLUCENT{1u << 3};
  static constexpr uint8_t SOUND_FLAG_LOOP{1u << 0};
  static constexpr uint8_t SOUND_FLAG_PAN{1u << 1};
  static constexpr uint8_t LIGHT_FLAG_SHADOWS{1u << 0};

  static void* allocSceneTemp(size_t bytes)
  {
    if (psramInit())
      return ps_malloc(bytes);

    return malloc(bytes);
  }

  static String joinPath(const char* dir, const char* rel)
  {
    String out = dir ? dir : "";
    if (!out.isEmpty() && out[out.length() - 1] != '/')
      out += '/';

    out += rel;
    return out;
  }

  StaticObject3D::StaticObject3D(uint32_t id, IGameScene3D& scene, SfxPlayer& audio, uint16_t type_id)
      : IGameObject3D(id, type_id, scene, audio)
  {
  }

  void StaticObject3D::configure(const Mesh3D* mesh, const Material3D& material, bool is_rigid, float collider_radius)
  {
    _owned_material = material;
    _mesh.mesh = mesh;
    _mesh.material = &_owned_material;
    _mesh.is_visible = (mesh != nullptr);
    _physics.is_rigid = is_rigid;
    _physics.collider_radius = collider_radius;
  }

  size_t StaticObject3D::getDataSize() const
  {
    return 0;
  }

  void StaticObject3D::serialize(DataStream&) const
  {
  }

  void StaticObject3D::deserialize(DataStream&)
  {
  }

  void StaticObject3D::__update()
  {
  }

  SceneLoader3D::~SceneLoader3D()
  {
    clear();
  }

  void SceneLoader3D::clear()
  {
    _meshes.clear();

    for (const LoadedTexture& tex : _textures)
    {
      if (tex.res_id != 0)
        _res.deleteResByID(tex.res_id);
    }

    for (const LoadedSound& snd : _sounds)
    {
      if (snd.res_id != 0)
        _res.deleteResByID(snd.res_id);
    }

    _textures.clear();
    _sounds.clear();
  }

  bool SceneLoader3D::loadScene(const char* p3s_path,
                                const char* assets_dir,
                                IGameScene3D& scene,
                                ObjectFactoryFn factory)
  {
    clear();

    if (!p3s_path)
      return false;

    const size_t file_size = _fs.getFileSize(p3s_path);
    if (file_size < sizeof(P3SHeader))
    {
      log_e("SceneLoader3D: файл сцени порожній або пошкоджений: %s", p3s_path);
      return false;
    }

    uint8_t* raw = static_cast<uint8_t*>(allocSceneTemp(file_size));
    if (!raw)
    {
      log_e("SceneLoader3D: недостатньо пам'яті для читання %s", p3s_path);
      return false;
    }

    if (_fs.readFile(p3s_path, raw, file_size) != file_size)
    {
      free(raw);
      return false;
    }

    size_t offset = 0;
    P3SHeader hdr{};
    memcpy(&hdr, raw, sizeof(P3SHeader));
    offset += sizeof(P3SHeader);

    if (memcmp(hdr.magic, "P3S4", 4) != 0)
    {
      free(raw);
      log_e("SceneLoader3D: невірна сигнатура .p3s (очікується P3S4) у файлі %s", p3s_path);
      return false;
    }

    auto readString = [&](String& out_str) -> bool
    {
      if (offset >= file_size)
        return false;

      const uint8_t len = raw[offset++];
      if (offset + len > file_size)
        return false;

      char buf[256];
      memcpy(buf, raw + offset, len);
      buf[len] = '\0';
      offset += len;

      out_str = buf;
      return true;
    };

    // Завантажуємо унікальні меші
    _meshes.resize(hdr.mesh_count);
    for (uint16_t i = 0; i < hdr.mesh_count; ++i)
    {
      String rel_path;
      if (!readString(rel_path))
      {
        free(raw);
        clear();
        return false;
      }

      const String full_path = joinPath(assets_dir, rel_path.c_str());
      if (!MeshLoader3D::load(full_path.c_str(), _meshes[i]))
      {
        log_e("SceneLoader3D: не вдалося завантажити меш %s", full_path.c_str());
        free(raw);
        clear();
        return false;
      }
    }

    // Завантажуємо текстури через ResManager (з кешуванням вказівника та розмірів)
    _textures.resize(hdr.tex_count);

    for (uint16_t i = 0; i < hdr.tex_count; ++i)
    {
      String rel_path;
      if (!readString(rel_path))
      {
        free(raw);
        clear();
        return false;
      }

      const String full_path = joinPath(assets_dir, rel_path.c_str());
      const uint32_t res_id = _res.load(full_path.c_str());
      if (res_id == 0)
      {
        log_e("SceneLoader3D: не вдалося завантажити текстуру %s", full_path.c_str());
        free(raw);
        clear();
        return false;
      }

      _textures[i].res_id = res_id;

      const IResource* res = _res.getResByID(res_id);
      if (res && res->getType() == IResource::TYPE_IMAGE)
      {
        const auto* img_res = static_cast<const ImageResource*>(res);
        _textures[i].data = static_cast<const uint16_t*>(img_res->getData());
        _textures[i].width = img_res->getWidth();
        _textures[i].height = img_res->getHeight();
      }
    }

    // Завантажуємо унікальні 3D-аудіофайли (.wav) через ResManager
    _sounds.resize(hdr.sound_file_count);
    for (uint16_t i = 0; i < hdr.sound_file_count; ++i)
    {
      String rel_path;
      if (!readString(rel_path))
      {
        free(raw);
        clear();
        return false;
      }

      const String full_path = joinPath(assets_dir, rel_path.c_str());
      const uint32_t res_id = _res.load(full_path.c_str());
      if (res_id == 0)
      {
        log_e("SceneLoader3D: не вдалося завантажити звук %s", full_path.c_str());
        continue;
      }

      _sounds[i].res_id = res_id;
      const IResource* res = _res.getResByID(res_id);
      if (res && res->getType() == IResource::TYPE_AUDIO)
      {
        const auto* audio_res = static_cast<const AudioResource*>(res);
        _sounds[i].data = static_cast<const uint8_t*>(audio_res->getData());
        _sounds[i].length = static_cast<uint32_t>(audio_res->getDataSize());
      }
    }

    // Налаштовуємо камеру та світло сцени
    Camera3D& cam = scene.getCamera();
    cam.setPosition(hdr.cam_pos[0], hdr.cam_pos[1], hdr.cam_pos[2]);
    cam.setRotation(hdr.cam_rot[0], hdr.cam_rot[1], hdr.cam_rot[2]);
    const uint16_t view_h = scene.getRenderer().getViewHeight();
    const float aspect = (view_h > 0)
        ? (static_cast<float>(scene.getRenderer().getViewWidth()) / static_cast<float>(view_h))
        : 1.0f;
    cam.setPerspective(hdr.cam_fov > 5.0f ? hdr.cam_fov : 60.0f, aspect, 0.2f, 120.0f);

    Light3D& light = scene.getLight();
    light.direction = Vec3{hdr.light_dir[0], hdr.light_dir[1], hdr.light_dir[2]}.normalized();
    light.ambient = hdr.light_ambient;
    light.diffuse = hdr.light_diffuse;
    light.sky_top_color = hdr.sky_top_color;
    light.sky_bottom_color = hdr.sky_bot_color;
    light.fog_color = hdr.fog_color;
    light.fog_start = hdr.fog_start;
    light.fog_end = hdr.fog_end;
    light.enable_fog = hdr.enable_fog != 0;
    light.enable_sky_gradient = hdr.enable_sky_grad != 0;
    light.clearPointLights();

    const uint8_t pl_cnt = (hdr.point_light_cnt <= config3d::MAX_POINT_LIGHTS) ? hdr.point_light_cnt : config3d::MAX_POINT_LIGHTS;
    for (uint8_t i = 0; i < pl_cnt; ++i)
    {
      const P3SPointLight& pl = hdr.point_lights[i];
      int8_t slot = -1;
      if (pl.outer_deg > 0.0f)
      {
        slot = light.addSpotLight({pl.pos[0], pl.pos[1], pl.pos[2]},
                                  {pl.dir[0], pl.dir[1], pl.dir[2]},
                                  pl.radius,
                                  pl.inner_deg,
                                  pl.outer_deg,
                                  pl.intensity,
                                  pl.color_565);
      }
      else
      {
        slot = light.addPointLight({pl.pos[0], pl.pos[1], pl.pos[2]}, pl.radius, pl.intensity, pl.color_565);
      }

      if (slot >= 0)
        light.point_lights[slot].cast_shadows = (pl.flags & LIGHT_FLAG_SHADOWS) != 0;
    }

    // Перевіряємо цілісність секції об'єктів до зміни стану сцени та запуску аудіо
    const size_t objs_bytes = static_cast<size_t>(hdr.object_count) * sizeof(P3SObjectDesc);
    if (offset + objs_bytes > file_size)
    {
      free(raw);
      clear();
      return false;
    }

    // Реєструємо просторові 3D-джерела звуку зі сцени
    Audio3D& audio3d = scene.getAudio3D();
    audio3d.clear();
    const uint8_t snd_cnt = (hdr.sound_src_cnt <= config3d::MAX_SOUND_SOURCES) ? hdr.sound_src_cnt : config3d::MAX_SOUND_SOURCES;
    for (uint8_t i = 0; i < snd_cnt; ++i)
    {
      const P3SSoundSource& ss = hdr.sound_sources[i];
      if (ss.sound_idx >= _sounds.size() || !_sounds[ss.sound_idx].data || _sounds[ss.sound_idx].length < 2)
        continue;

      const LoadedSound& snd = _sounds[ss.sound_idx];
      SFX* sfx = new SFX(snd.data, snd.length);
      audio3d.addSource(sfx,
                        {ss.pos[0], ss.pos[1], ss.pos[2]},
                        ss.max_dist,
                        ss.min_dist,
                        ss.max_volume,
                        (ss.flags & SOUND_FLAG_LOOP) != 0,
                        (ss.flags & SOUND_FLAG_PAN) != 0);
    }

    // Створюємо об'єкти сцени

    for (uint16_t i = 0; i < hdr.object_count; ++i)
    {
      P3SObjectDesc desc{};
      memcpy(&desc, raw + offset, sizeof(P3SObjectDesc));
      offset += sizeof(P3SObjectDesc);

      const Mesh3D* mesh_ptr = (desc.mesh_idx != INVALID_ASSET_IDX && desc.mesh_idx < _meshes.size())
          ? &_meshes[desc.mesh_idx]
          : nullptr;

      Material3D mat{};
      mat.color = desc.color_565;
      mat.mode = (desc.render_mode <= RENDER_GOURAUD_SHADED)
          ? static_cast<RenderMode>(desc.render_mode)
          : RENDER_FLAT_SHADED;
      mat.double_sided = (desc.flags & FLAG_DOUBLE_SIDED) != 0;
      mat.has_transparency = (desc.flags & FLAG_TRANSPARENT) != 0;
      mat.is_translucent = (desc.flags & FLAG_TRANSLUCENT) != 0;

      if (desc.tex_idx != INVALID_ASSET_IDX && desc.tex_idx < _textures.size())
      {
        const LoadedTexture& tex = _textures[desc.tex_idx];
        mat.texture = tex.data;
        mat.tex_w = tex.width;
        mat.tex_h = tex.height;
      }

      IGameObject3D* obj = nullptr;
      if (factory)
        obj = factory(desc, mesh_ptr, mat);

      if (!obj && mesh_ptr)
      {
        StaticObject3D* static_obj = scene.createObject<StaticObject3D>(desc.type_id);
        static_obj->configure(mesh_ptr, mat, (desc.flags & FLAG_IS_RIGID) != 0, desc.collider_radius);
        obj = static_obj;
      }

      if (obj)
      {
        obj->getTransform().setPosition(desc.pos[0], desc.pos[1], desc.pos[2]);
        obj->getTransform().setRotation(desc.rot[0], desc.rot[1], desc.rot[2]);
        obj->getTransform().setScale({desc.scale[0], desc.scale[1], desc.scale[2]});
        scene.addObject(*obj);
      }
    }

    free(raw);
    return true;
  }
}  // namespace pixeler
