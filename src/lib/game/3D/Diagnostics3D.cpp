#include "Diagnostics3D.h"

#if ENGINE3D_DIAGNOSTICS_ENABLED
#include "defines.h"

namespace pixeler
{
  void Diagnostics3D::beginFrame()
  {
    _frame_start_us = diagnostic3DMicros();
  }

  void Diagnostics3D::endFrame(uint32_t now_ms, uint32_t sram_bytes, uint32_t pool_bytes, uint32_t active_objects)
  {
    const uint32_t frame_us = diagnostic3DMicros() - _frame_start_us;
    timings.frame_total_us += frame_us;
    if (frame_us > timings.frame_max_us)
      timings.frame_max_us = frame_us;

    memory.sram_bytes = sram_bytes;
    memory.pool_bytes = pool_bytes;
    memory.active_objects = active_objects;
    ++_frame_count;

    if (_period_start_ms == 0)
    {
      _period_start_ms = now_ms;
      return;
    }

    const uint32_t elapsed_ms = now_ms - _period_start_ms;
    if (elapsed_ms >= config3d::DIAGNOSTICS_PERIOD_MS)
    {
      report(elapsed_ms);
      _period_start_ms = now_ms;
    }
  }

  void Diagnostics3D::report(uint32_t elapsed_ms)
  {
    if (_frame_count == 0)
      return;

    const uint32_t frames = _frame_count;
    const float fps = (elapsed_ms > 0) ? (static_cast<float>(frames) * 1000.0f / static_cast<float>(elapsed_ms)) : 0.0f;
    const uint32_t avg_frame = timings.frame_total_us / frames;

    log_i("3D diagnostics (%u frames in %u ms, %.1f FPS):", frames, elapsed_ms, fps);
    log_i("  timings (avg us/frame, max frame %u us):", timings.frame_max_us);
    log_i("    total: %u | update: %u | terrain: %u | objects: %u",
          avg_frame,
          timings.scene_update_us / frames,
          timings.terrain_submit_us / frames,
          timings.objects_submit_us / frames);
    log_i("    clear: %u | raster: %u | blit: %u | ui: %u",
          timings.tile_clear_us / frames,
          timings.raster_us / frames,
          timings.blit_us / frames,
          timings.ui_us / frames);

    if (timings.water_us > 0 || timings.anim_us > 0 || timings.audio_us > 0 || geometry.sound_sources_active > 0)
      log_i("    water: %u | anim: %u | audio: %u (%u srcs)",
            timings.water_us / frames,
            timings.anim_us / frames,
            timings.audio_us / frames,
            geometry.sound_sources_active / frames);

    if (physics.raycasts > 0 || physics.spatial_queries > 0 || physics.shadow_casters > 0 || physics.terrain_probes > 0)
      log_i("    raycast: %u (%u/%u hits) | query: %u (%u) | shadows: %u (%u) | terrain-q: %u (%u)",
            timings.raycast_us / frames,
            physics.raycast_hits / frames,
            physics.raycasts / frames,
            timings.query_us / frames,
            physics.spatial_queries / frames,
            timings.shadow_submit_us / frames,
            physics.shadow_casters / frames,
            timings.terrain_query_us / frames,
            physics.terrain_probes / frames);

    log_i("  geometry (avg/frame):");
    log_i("    meshes: %u submitted, %u frustum-culled, %u dist-culled, %u occl, %u lod | billboards: %u",
          geometry.meshes_submitted / frames,
          geometry.meshes_frustum_culled / frames,
          geometry.meshes_distance_culled / frames,
          geometry.meshes_occluded / frames,
          geometry.meshes_lod_downgraded / frames,
          geometry.billboards_submitted / frames);
    log_i("    tris: %u in -> %u rendered (near-cull: %u, clip: %u, back-cull: %u, screen-cull: %u)",
          geometry.tris_input / frames,
          geometry.tris_rendered / frames,
          geometry.tris_near_culled / frames,
          geometry.tris_near_clipped / frames,
          geometry.tris_backface_culled / frames,
          geometry.tris_screen_culled / frames);

    if (geometry.tris_overflow > 0 || raster.bins_overflow > 0)
      log_i("    OVERFLOWS (period): tris=%u, bins=%u", geometry.tris_overflow, raster.bins_overflow);

    if (geometry.point_lights_active > 0)
      log_i("    point lights: %u active, %u tris shaded, %u us/frame",
            geometry.point_lights_active / frames,
            geometry.point_light_tris / frames,
            timings.point_light_us / frames);

    const float overdraw = (raster.pixels_z_passed > 0)
        ? (static_cast<float>(raster.pixels_tested) / static_cast<float>(raster.pixels_z_passed))
        : 0.0f;

    log_i("  raster (avg/frame):");
    log_i("    tiles: %u/%u active | bins: %u",
          raster.tiles_active / frames,
          raster.tiles_total / frames,
          raster.bins_used / frames);
    log_i("    pixels: %u tested, %u z-passed (overdraw %.2fx) | flat: %u, tex: %u, trans: %u",
          raster.pixels_tested / frames,
          raster.pixels_z_passed / frames,
          overdraw,
          raster.pixels_flat / frames,
          raster.pixels_textured / frames,
          raster.pixels_translucent / frames);

    log_i("  memory: SRAM %u B | pools %u B | objects %u",
          memory.sram_bytes,
          memory.pool_bytes,
          memory.active_objects);

    reset();
  }

  void Diagnostics3D::reset()
  {
    timings = {};
    geometry = {};
    raster = {};
    physics = {};
    _frame_count = 0;
  }
}  // namespace pixeler
#endif  // ENGINE3D_DIAGNOSTICS_ENABLED
