#include "MeshLoader3D.h"

#include <cstdlib>
#include <cstring>

#include "defines.h"
#include "manager/FileManager.h"

namespace pixeler
{
  static void* allocTempBuf(size_t bytes)
  {
    if (bytes == 0)
      return nullptr;

    if (psramInit())
      return ps_malloc(bytes);

    return malloc(bytes);
  }

  static bool endsWithIgnoreCase(const char* str, const char* suffix)
  {
    const size_t str_len = strlen(str);
    const size_t suf_len = strlen(suffix);
    if (str_len < suf_len)
      return false;

    const char* tail = str + (str_len - suf_len);
    for (size_t i = 0; i < suf_len; ++i)
    {
      char a = tail[i];
      char b = suffix[i];
      if (a >= 'A' && a <= 'Z')
        a = static_cast<char>(a - 'A' + 'a');
      if (b >= 'A' && b <= 'Z')
        b = static_cast<char>(b - 'A' + 'a');
      if (a != b)
        return false;
    }

    return true;
  }

  static int32_t resolveObjIndex(int32_t raw_idx, uint32_t count)
  {
    if (raw_idx > 0)
      return raw_idx - 1;

    if (raw_idx < 0)
      return static_cast<int32_t>(count) + raw_idx;

    return -1;
  }

  bool MeshLoader3D::load(const char* path, Mesh3D& out_mesh)
  {
    if (!path)
      return false;

    if (endsWithIgnoreCase(path, ".p3m"))
      return loadP3M(path, out_mesh);

    if (endsWithIgnoreCase(path, ".obj"))
      return loadOBJ(path, out_mesh);

    log_e("MeshLoader3D: непідтримуване розширення файлу %s", path);
    return false;
  }

  bool MeshLoader3D::loadP3M(const char* path, Mesh3D& out_mesh)
  {
    if (!path)
      return false;

    FILE* file = _fs.openFile(path, "rb");
    if (!file)
    {
      log_e("MeshLoader3D: не вдалося відкрити .p3m: %s", path);
      return false;
    }

    P3MHeader hdr{};
    if (!_fs.readFromFileExact(file, &hdr, sizeof(P3MHeader)))
    {
      _fs.closeFile(file);
      log_e("MeshLoader3D: пошкоджений заголовок .p3m: %s", path);
      return false;
    }

    if (memcmp(hdr.magic, "P3M1", 4) != 0 || hdr.vertex_count == 0 || hdr.index_count < 3)
    {
      _fs.closeFile(file);
      log_e("MeshLoader3D: невірний формат .p3m: %s", path);
      return false;
    }

    // Читаємо вершини та індекси напряму в цільові буфери Mesh3D без проміжної копії в RAM
    if (!out_mesh.allocate(hdr.vertex_count, hdr.index_count))
    {
      _fs.closeFile(file);
      return false;
    }

    const size_t verts_bytes = static_cast<size_t>(hdr.vertex_count) * sizeof(Vertex3D);
    const size_t inds_bytes = static_cast<size_t>(hdr.index_count) * sizeof(uint16_t);

    const bool ok = _fs.readFromFileExact(file, out_mesh.getMutableVertices(), verts_bytes) &&
        _fs.readFromFileExact(file, out_mesh.getMutableIndices(), inds_bytes);
    _fs.closeFile(file);

    if (!ok)
    {
      out_mesh.clear();
      log_e("MeshLoader3D: неповні дані у .p3m: %s", path);
      return false;
    }

    const uint16_t* inds = out_mesh.getIndices();
    for (uint32_t i = 0; i < hdr.index_count; ++i)
    {
      if (inds[i] >= hdr.vertex_count)
      {
        out_mesh.clear();
        log_e("MeshLoader3D: некоректний індекс вершини у .p3m: %s", path);
        return false;
      }
    }

    out_mesh.recalculateBounds();
    return true;
  }

  bool MeshLoader3D::loadOBJ(const char* path, Mesh3D& out_mesh)
  {
    if (!path)
      return false;

    const size_t file_size = _fs.getFileSize(path);
    if (file_size == 0)
    {
      log_e("MeshLoader3D: файл .obj порожній або не знайдений: %s", path);
      return false;
    }

    char* text = static_cast<char*>(allocTempBuf(file_size + 1));
    if (!text)
    {
      log_e("MeshLoader3D: недостатньо пам'яті для читання %s", path);
      return false;
    }

    if (_fs.readFile(path, text, file_size) != file_size)
    {
      free(text);
      return false;
    }

    text[file_size] = '\0';

    // Прохід 1: підрахунок розмірів, щоб усі буфери виділити одразу в PSRAM (без std::vector у SRAM)
    uint32_t pos_cnt = 0;
    uint32_t uv_cnt = 0;
    uint32_t nrm_cnt = 0;
    uint32_t out_vert_cnt = 0;
    uint32_t out_ind_cnt = 0;

    for (const char* ptr = text; *ptr;)
    {
      while (*ptr == ' ' || *ptr == '\t' || *ptr == '\r')
        ++ptr;

      const char* line_end = ptr;
      while (*line_end && *line_end != '\n')
        ++line_end;

      if (ptr[0] == 'v' && ptr[1] == ' ')
      {
        ++pos_cnt;
      }
      else if (ptr[0] == 'v' && ptr[1] == 't' && ptr[2] == ' ')
      {
        ++uv_cnt;
      }
      else if (ptr[0] == 'v' && ptr[1] == 'n' && ptr[2] == ' ')
      {
        ++nrm_cnt;
      }
      else if (ptr[0] == 'f' && ptr[1] == ' ')
      {
        uint32_t face_verts = 0;
        const char* cur = ptr + 2;
        while (cur < line_end)
        {
          while (cur < line_end && (*cur == ' ' || *cur == '\t' || *cur == '\r'))
            ++cur;

          if (cur >= line_end)
            break;

          ++face_verts;
          while (cur < line_end && *cur != ' ' && *cur != '\t' && *cur != '\r')
            ++cur;
        }

        if (face_verts >= 3)
        {
          if (face_verts > 16)
            face_verts = 16;

          out_vert_cnt += face_verts;
          out_ind_cnt += (face_verts - 2) * 3;
        }
      }

      ptr = (*line_end == '\n') ? (line_end + 1) : line_end;
    }

    if (pos_cnt == 0 || out_vert_cnt == 0 || out_ind_cnt < 3 || out_vert_cnt > 65535 || out_ind_cnt > 65535)
    {
      free(text);
      log_e("MeshLoader3D: некоректна або надто велика геометрія .obj: %s", path);
      return false;
    }

    Vec3* positions = static_cast<Vec3*>(allocTempBuf(sizeof(Vec3) * pos_cnt));
    Vec2* uvs = uv_cnt > 0 ? static_cast<Vec2*>(allocTempBuf(sizeof(Vec2) * uv_cnt)) : nullptr;
    Vec3* normals = nrm_cnt > 0 ? static_cast<Vec3*>(allocTempBuf(sizeof(Vec3) * nrm_cnt)) : nullptr;

    if (!positions || (uv_cnt > 0 && !uvs) || (nrm_cnt > 0 && !normals) ||
        !out_mesh.allocate(static_cast<uint16_t>(out_vert_cnt), static_cast<uint16_t>(out_ind_cnt)))
    {
      free(positions);
      free(uvs);
      free(normals);
      free(text);
      return false;
    }

    // Прохід 2: прямий запис вершин та індексів у цільові буфери Mesh3D
    Vertex3D* dst_verts = out_mesh.getMutableVertices();
    uint16_t* dst_inds = out_mesh.getMutableIndices();
    memset(dst_verts, 0, sizeof(Vertex3D) * out_vert_cnt);
    memset(dst_inds, 0, sizeof(uint16_t) * out_ind_cnt);

    uint32_t pi = 0;
    uint32_t ti = 0;
    uint32_t ni = 0;
    uint16_t vi_out = 0;
    uint16_t ii_out = 0;

    char* ptr = text;
    while (*ptr)
    {
      while (*ptr == ' ' || *ptr == '\t' || *ptr == '\r')
        ++ptr;

      char* line_end = ptr;
      while (*line_end && *line_end != '\n')
        ++line_end;

      const char saved_char = *line_end;
      *line_end = '\0';

      if (ptr[0] == 'v' && ptr[1] == ' ' && pi < pos_cnt)
      {
        char* cur = ptr + 2;
        const float x = strtof(cur, &cur);
        const float y = strtof(cur, &cur);
        const float z = strtof(cur, &cur);
        positions[pi++] = {x, y, z};
      }
      else if (ptr[0] == 'v' && ptr[1] == 't' && ptr[2] == ' ' && ti < uv_cnt)
      {
        char* cur = ptr + 3;
        const float u = strtof(cur, &cur);
        const float v = strtof(cur, &cur);
        uvs[ti++] = {u, 1.0f - v};
      }
      else if (ptr[0] == 'v' && ptr[1] == 'n' && ptr[2] == ' ' && ni < nrm_cnt)
      {
        char* cur = ptr + 3;
        const float x = strtof(cur, &cur);
        const float y = strtof(cur, &cur);
        const float z = strtof(cur, &cur);
        normals[ni++] = Vec3{x, y, z}.normalized();
      }
      else if (ptr[0] == 'f' && ptr[1] == ' ')
      {
        uint16_t face_indices[16];
        uint8_t face_count = 0;

        char* cur = ptr + 2;
        while (*cur && face_count < 16)
        {
          while (*cur == ' ' || *cur == '\t' || *cur == '\r')
            ++cur;

          if (!*cur || *cur == '#')
            break;

          char* tok_start = cur;
          const int32_t v_raw = static_cast<int32_t>(strtol(cur, &cur, 10));
          if (cur == tok_start)
          {
            while (*cur && *cur != ' ' && *cur != '\t' && *cur != '\r')
              ++cur;
            continue;
          }
          int32_t vt_raw = 0;
          int32_t vn_raw = 0;

          if (*cur == '/')
          {
            ++cur;
            if (*cur != '/' && *cur != ' ' && *cur != '\t' && *cur != '\0')
              vt_raw = static_cast<int32_t>(strtol(cur, &cur, 10));

            if (*cur == '/')
            {
              ++cur;
              if (*cur != ' ' && *cur != '\t' && *cur != '\0')
                vn_raw = static_cast<int32_t>(strtol(cur, &cur, 10));
            }
          }

          const int32_t p_idx = resolveObjIndex(v_raw, pi);
          if (p_idx < 0 || static_cast<uint32_t>(p_idx) >= pi)
            continue;

          Vertex3D vert{};
          vert.pos = positions[p_idx];

          const int32_t t_idx = resolveObjIndex(vt_raw, ti);
          if (uvs && t_idx >= 0 && static_cast<uint32_t>(t_idx) < ti)
            vert.uv = uvs[t_idx];

          const int32_t n_idx = resolveObjIndex(vn_raw, ni);
          if (normals && n_idx >= 0 && static_cast<uint32_t>(n_idx) < ni)
            vert.normal = normals[n_idx];

          if (vi_out < out_vert_cnt)
          {
            face_indices[face_count++] = vi_out;
            dst_verts[vi_out++] = vert;
          }
        }

        for (uint8_t k = 1; k + 1 < face_count; ++k)
        {
          if (static_cast<uint32_t>(ii_out) + 3 <= out_ind_cnt)
          {
            dst_inds[ii_out++] = face_indices[0];
            dst_inds[ii_out++] = face_indices[k];
            dst_inds[ii_out++] = face_indices[k + 1];
          }
        }
      }

      if (saved_char == '\0')
        break;

      ptr = line_end + 1;
    }

    free(positions);
    free(uvs);
    free(normals);
    free(text);

    out_mesh.recalculateBounds();
    if (nrm_cnt == 0)
      out_mesh.recalculateNormals();

    return true;
  }
}  // namespace pixeler
