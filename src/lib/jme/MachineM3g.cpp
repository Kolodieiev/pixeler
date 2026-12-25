#include <algorithm>
#include <cstring>

#include "Machine.h"

namespace pixeler::jme
{
  static constexpr std::string_view VERTEX_ARRAY_3D = "javax/microedition/m3g/VertexArray";
  static constexpr std::string_view VERTEX_BUFFER_3D = "javax/microedition/m3g/VertexBuffer";
  static constexpr std::string_view TRIANGLE_STRIP_3D = "javax/microedition/m3g/TriangleStripArray";
  static constexpr std::string_view POLYGON_MODE_3D = "javax/microedition/m3g/PolygonMode";
  static constexpr std::string_view COMPOSITING_MODE_3D = "javax/microedition/m3g/CompositingMode";
  static constexpr std::string_view TEXTURE_2D_3D = "javax/microedition/m3g/Texture2D";
  static constexpr std::string_view MATERIAL_3D = "javax/microedition/m3g/Material";
  static constexpr std::string_view APPEARANCE_3D = "javax/microedition/m3g/Appearance";
  static constexpr std::string_view MESH_3D = "javax/microedition/m3g/Mesh";
  static constexpr std::string_view GROUP_3D = "javax/microedition/m3g/Group";
  static constexpr std::string_view WORLD_3D = "javax/microedition/m3g/World";
  static constexpr std::string_view FOG_3D = "javax/microedition/m3g/Fog";
  static constexpr std::string_view NODE_3D = "javax/microedition/m3g/Node";
  static constexpr std::string_view INDEX_BUFFER_3D = "javax/microedition/m3g/IndexBuffer";
  static constexpr std::string_view CAMERA_3D = "javax/microedition/m3g/Camera";
  static constexpr std::string_view BACKGROUND_3D = "javax/microedition/m3g/Background";
  static constexpr std::string_view IMAGE_2D = "javax/microedition/m3g/Image2D";
  static constexpr std::string_view NULL_POINTER = "java/lang/NullPointerException";
  static constexpr std::string_view ILLEGAL_ARG = "java/lang/IllegalArgumentException";
  static constexpr std::string_view INDEX_OOB = "java/lang/IndexOutOfBoundsException";
  static constexpr std::string_view OOM_ERROR = "java/lang/OutOfMemoryError";

  bool Machine::m3gOp(uint8_t opcode, MemberRef method, const Slot* values, uint16_t args, bool& handled)
  {
    const auto [owner, name, signature] = method;
    if (opcode == 0xb8)
      return false;

    if (owner == VERTEX_ARRAY_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "(III)V")
      {
        const int32_t num_verts = static_cast<int32_t>(values[1].bits);
        const int32_t num_comps = static_cast<int32_t>(values[2].bits);
        const int32_t comp_size = static_cast<int32_t>(values[3].bits);
        if (num_verts < 1 || num_verts > 65535 || num_comps < 2 || num_comps > 4 || (comp_size != 1 && comp_size != 2)) [[unlikely]]
          return raiseException(ILLEGAL_ARG);

        const uint32_t total = static_cast<uint32_t>(num_verts) * static_cast<uint32_t>(num_comps);
        const Slot data = allocate(total, comp_size == 1 ? 8u : 9u);
        if (data.kind != Kind::ARRAY) [[unlikely]]
          return raiseException(OOM_ERROR);

        fields = _heap.field(values[0], 0);
        if (!fields) [[unlikely]]
          return false;
        fields[0] = {static_cast<uint32_t>(num_verts), Kind::INT};
        fields[1] = {static_cast<uint32_t>(num_comps), Kind::INT};
        fields[2] = {static_cast<uint32_t>(comp_size), Kind::INT};
        fields[3] = data;
        _top -= args;
        return true;
      }

      if ((name == "set" || name == "get") && (signature == "(II[B)V" || signature == "(II[S)V"))
      {
        if (values[3].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);

        const uint8_t want_size = signature[4] == 'B' ? 1u : 2u;
        const int32_t first = static_cast<int32_t>(values[1].bits);
        const int32_t count = static_cast<int32_t>(values[2].bits);
        const uint32_t num_verts = fields[0].bits;
        const uint32_t num_comps = fields[1].bits;
        if (fields[2].bits != want_size) [[unlikely]]
          return raiseException("java/lang/IllegalStateException");
        if (count < 0) [[unlikely]]
          return raiseException(ILLEGAL_ARG);
        if (first < 0 || static_cast<uint32_t>(first) + static_cast<uint32_t>(count) > num_verts) [[unlikely]]
          return raiseException(INDEX_OOB);

        const uint32_t elem_offset = static_cast<uint32_t>(first) * num_comps;
        const uint32_t elem_count = static_cast<uint32_t>(count) * num_comps;
        if (want_size == 1u)
        {
          uint32_t dst_len = 0;
          uint32_t arg_len = 0;
          uint8_t* dst = _heap.bytes(fields[3], dst_len);
          uint8_t* arg = _heap.bytes(values[3], arg_len);
          if (!dst || !arg || elem_offset + elem_count > dst_len) [[unlikely]]
            return false;
          if (arg_len < elem_count) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          if (elem_count)
          {
            if (name == "set")
              std::memcpy(dst + elem_offset, arg, elem_count);
            else
              std::memcpy(arg, dst + elem_offset, elem_count);
          }
        }
        else
        {
          uint32_t dst_len = 0;
          uint32_t arg_len = 0;
          int16_t* dst = _heap.shorts(fields[3], dst_len);
          int16_t* arg = _heap.shorts(values[3], arg_len);
          if (!dst || !arg || elem_offset + elem_count > dst_len) [[unlikely]]
            return false;
          if (arg_len < elem_count) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          if (elem_count)
          {
            if (name == "set")
              std::memcpy(dst + elem_offset, arg, elem_count * sizeof(int16_t));
            else
              std::memcpy(arg, dst + elem_offset, elem_count * sizeof(int16_t));
          }
        }
        _top -= args;
        return true;
      }

      if (signature == "()I" && (name == "getVertexCount" || name == "getComponentCount" || name == "getComponentType"))
      {
        const uint8_t idx = name == "getVertexCount" ? 0 : (name == "getComponentCount" ? 1 : 2);
        _slots[_top - 1] = fields[idx];
        return true;
      }

      handled = false;
      return false;
    }

    if (owner == VERTEX_BUFFER_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        fields[0] = {0, Kind::NIL};
        fields[1] = {0x3f800000u, Kind::INT};
        fields[2] = {0, Kind::INT};
        fields[3] = {0, Kind::INT};
        fields[4] = {0, Kind::INT};
        fields[5] = {0, Kind::NIL};
        fields[6] = {0, Kind::NIL};
        fields[7] = {0xffffffffu, Kind::INT};
        fields[8] = {0, Kind::NIL};
        fields[9] = {0x3f800000u, Kind::INT};
        fields[10] = {0, Kind::INT};
        fields[11] = {0, Kind::INT};
        fields[12] = {0, Kind::INT};
        fields[13] = {0, Kind::INT};
        _top -= args;
        return true;
      }

      if (name == "setPositions" && signature == "(Ljavax/microedition/m3g/VertexArray;F[F)V")
      {
        if (values[1].kind != Kind::NIL)
        {
          if (!instanceOf(values[1], VERTEX_ARRAY_3D)) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          const Slot* va = _heap.field(values[1], 0);
          if (!va || va[1].bits != 3) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          fields[13] = va[0];
        }
        fields[0] = values[1];
        fields[1] = values[2];
        if (values[3].kind != Kind::NIL)
        {
          uint32_t len = 0;
          const float* bias = _heap.floats(values[3], len);
          if (!bias || len < 3) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          for (uint8_t i = 0; i < 3; ++i)
            std::memcpy(&fields[2 + i].bits, &bias[i], sizeof(float));
        }
        else
        {
          fields[2] = fields[3] = fields[4] = {0, Kind::INT};
        }
        _top -= args;
        return true;
      }

      if (name == "getPositions" && signature == "([F)Ljavax/microedition/m3g/VertexArray;")
      {
        if (values[1].kind != Kind::NIL && fields[0].kind != Kind::NIL)
        {
          uint32_t len = 0;
          float* out = _heap.floats(values[1], len);
          if (!out || len < 4) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          std::memcpy(&out[0], &fields[1].bits, sizeof(float));
          for (uint8_t i = 0; i < 3; ++i)
            std::memcpy(&out[1 + i], &fields[2 + i].bits, sizeof(float));
        }
        _slots[_top - args] = fields[0];
        _top -= args - 1;
        return true;
      }

      if ((name == "setNormals" || name == "setColors") && signature == "(Ljavax/microedition/m3g/VertexArray;)V")
      {
        if (values[1].kind != Kind::NIL)
        {
          if (!instanceOf(values[1], VERTEX_ARRAY_3D)) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          const Slot* va = _heap.field(values[1], 0);
          if (!va) [[unlikely]]
            return false;
          if (!fields[13].bits)
            fields[13] = va[0];
        }
        fields[name == "setNormals" ? 5 : 6] = values[1];
        _top -= args;
        return true;
      }

      if ((name == "getNormals" || name == "getColors") && signature == "()Ljavax/microedition/m3g/VertexArray;")
      {
        _slots[_top - 1] = fields[name == "getNormals" ? 5 : 6];
        return true;
      }

      if (name == "setDefaultColor" && signature == "(I)V")
      {
        fields[7] = values[1];
        _top -= args;
        return true;
      }

      if (name == "getDefaultColor" && signature == "()I")
      {
        _slots[_top - 1] = fields[7];
        return true;
      }

      if (name == "setTexCoords" && signature == "(ILjavax/microedition/m3g/VertexArray;F[F)V")
      {
        const uint32_t unit = values[1].bits;
        if (unit >= 2) [[unlikely]]
          return raiseException(INDEX_OOB);
        if (unit == 0)
        {
          if (values[2].kind != Kind::NIL)
          {
            if (!instanceOf(values[2], VERTEX_ARRAY_3D)) [[unlikely]]
              return raiseException(ILLEGAL_ARG);
            const Slot* va = _heap.field(values[2], 0);
            if (!va) [[unlikely]]
              return false;
            if (!fields[13].bits)
              fields[13] = va[0];
          }
          fields[8] = values[2];
          fields[9] = values[3];
          if (values[4].kind != Kind::NIL)
          {
            uint32_t len = 0;
            const float* bias = _heap.floats(values[4], len);
            if (!bias || len < 2) [[unlikely]]
              return raiseException(ILLEGAL_ARG);
            const uint8_t n = len >= 3 ? 3 : 2;
            fields[10] = fields[11] = fields[12] = {0, Kind::INT};
            for (uint8_t i = 0; i < n; ++i)
              std::memcpy(&fields[10 + i].bits, &bias[i], sizeof(float));
          }
          else
          {
            fields[10] = fields[11] = fields[12] = {0, Kind::INT};
          }
        }
        _top -= args;
        return true;
      }

      if (name == "getTexCoords" && signature == "(I[F)Ljavax/microedition/m3g/VertexArray;")
      {
        const uint32_t unit = values[1].bits;
        if (unit >= 2) [[unlikely]]
          return raiseException(INDEX_OOB);
        if (unit == 0 && values[2].kind != Kind::NIL && fields[8].kind != Kind::NIL)
        {
          uint32_t len = 0;
          float* out = _heap.floats(values[2], len);
          if (!out || len < 4) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          std::memcpy(&out[0], &fields[9].bits, sizeof(float));
          for (uint8_t i = 0; i < 3; ++i)
            std::memcpy(&out[1 + i], &fields[10 + i].bits, sizeof(float));
        }
        _slots[_top - args] = unit == 0 ? fields[8] : Slot{0, Kind::NIL};
        _top -= args - 1;
        return true;
      }

      if (name == "getVertexCount" && signature == "()I")
      {
        _slots[_top - 1] = fields[13];
        return true;
      }

      handled = false;
      return false;
    }

    if (owner == TRIANGLE_STRIP_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && (signature == "(I[I)V" || signature == "([I[I)V"))
      {
        const bool implicit = signature[1] == 'I';
        if (values[2].kind == Kind::NIL || (!implicit && values[1].kind == Kind::NIL)) [[unlikely]]
          return raiseException(NULL_POINTER);

        uint32_t strips_len = 0;
        const uint32_t* strips = _heap.integers(values[2], strips_len);
        if (!strips || !strips_len) [[unlikely]]
          return raiseException(ILLEGAL_ARG);

        uint32_t total_indices = 0;
        for (uint32_t i = 0; i < strips_len; ++i)
        {
          const int32_t s = static_cast<int32_t>(strips[i]);
          if (s < 3) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          total_indices += static_cast<uint32_t>(s);
        }

        const Slot strips_copy = allocate(strips_len, 10u);
        if (strips_copy.kind != Kind::ARRAY) [[unlikely]]
          return raiseException(OOM_ERROR);
        uint32_t copy_len = 0;
        uint32_t* dst_strips = _heap.integers(strips_copy, copy_len);
        const uint32_t* src_strips = _heap.integers(values[2], strips_len);
        if (!dst_strips || !src_strips) [[unlikely]]
          return false;
        std::memcpy(dst_strips, src_strips, strips_len * sizeof(uint32_t));

        Slot indices_copy{0, Kind::NIL};
        if (!implicit)
        {
          uint32_t idx_len = 0;
          const uint32_t* src_idx = _heap.integers(values[1], idx_len);
          if (!src_idx || idx_len < total_indices) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          indices_copy = allocate(total_indices, 10u);
          if (indices_copy.kind != Kind::ARRAY) [[unlikely]]
            return raiseException(OOM_ERROR);
          uint32_t dst_idx_len = 0;
          uint32_t* dst_idx = _heap.integers(indices_copy, dst_idx_len);
          src_idx = _heap.integers(values[1], idx_len);
          if (!dst_idx || !src_idx) [[unlikely]]
            return false;
          std::memcpy(dst_idx, src_idx, total_indices * sizeof(uint32_t));
        }

        fields = _heap.field(values[0], 0);
        if (!fields) [[unlikely]]
          return false;
        fields[0] = indices_copy;
        fields[1] = {implicit ? values[1].bits : 0u, Kind::INT};
        fields[2] = strips_copy;
        _top -= args;
        return true;
      }

      if (name == "getIndexCount" && signature == "()I")
      {
        uint32_t strips_len = 0;
        const uint32_t* strips = _heap.integers(fields[2], strips_len);
        uint32_t total = 0;
        if (strips)
          for (uint32_t i = 0; i < strips_len; ++i)
            total += (strips[i] - 2u) * 3u;
        _slots[_top - 1] = {total, Kind::INT};
        return true;
      }

      handled = false;
      return false;
    }

    if (owner == POLYGON_MODE_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        fields[0] = {160u, Kind::INT};  // CULL_BACK
        fields[1] = {168u, Kind::INT};  // WINDING_CCW
        fields[2] = {165u, Kind::INT};  // SHADE_SMOOTH
        fields[3] = {0u, Kind::INT};
        fields[4] = {0u, Kind::INT};
        fields[5] = {0u, Kind::INT};
        _top -= args;
        return true;
      }
      if ((name == "setCulling" || name == "setWinding" || name == "setShading") && signature == "(I)V")
      {
        const uint8_t idx = name == "setCulling" ? 0 : (name == "setWinding" ? 1 : 2);
        fields[idx] = values[1];
        _top -= args;
        return true;
      }
      if ((name == "getCulling" || name == "getWinding" || name == "getShading") && signature == "()I")
      {
        const uint8_t idx = name == "getCulling" ? 0 : (name == "getWinding" ? 1 : 2);
        _slots[_top - 1] = fields[idx];
        return true;
      }
      if ((name == "setTwoSidedLightingEnable" || name == "setLocalCameraLightingEnable" || name == "setPerspectiveCorrectionEnable") &&
          signature == "(Z)V")
      {
        const uint8_t idx = name == "setTwoSidedLightingEnable" ? 3 : (name == "setLocalCameraLightingEnable" ? 4 : 5);
        fields[idx] = {static_cast<uint32_t>(values[1].bits != 0), Kind::INT};
        _top -= args;
        return true;
      }
      if ((name == "isTwoSidedLightingEnabled" || name == "isLocalCameraLightingEnabled" || name == "isPerspectiveCorrectionEnabled") &&
          signature == "()Z")
      {
        const uint8_t idx = name == "isTwoSidedLightingEnabled" ? 3 : (name == "isLocalCameraLightingEnabled" ? 4 : 5);
        _slots[_top - 1] = fields[idx];
        return true;
      }
      handled = false;
      return false;
    }

    if (owner == COMPOSITING_MODE_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        fields[0] = {68u, Kind::INT};  // REPLACE
        fields[1] = {0u, Kind::INT};
        fields[2] = {0u, Kind::INT};
        fields[3] = {0u, Kind::INT};
        fields[4] = {1u, Kind::INT};
        fields[5] = {1u, Kind::INT};
        fields[6] = {1u, Kind::INT};
        fields[7] = {1u, Kind::INT};
        _top -= args;
        return true;
      }
      if (name == "setBlending" && signature == "(I)V")
      {
        fields[0] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getBlending" && signature == "()I")
      {
        _slots[_top - 1] = fields[0];
        return true;
      }
      if (name == "setAlphaThreshold" && signature == "(F)V")
      {
        fields[1] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getAlphaThreshold" && signature == "()F")
      {
        _slots[_top - 1] = fields[1];
        return true;
      }
      if (name == "setDepthOffset" && signature == "(FF)V")
      {
        fields[2] = values[1];
        fields[3] = values[2];
        _top -= args;
        return true;
      }
      if ((name == "getDepthOffsetFactor" || name == "getDepthOffsetUnits") && signature == "()F")
      {
        _slots[_top - 1] = fields[name == "getDepthOffsetFactor" ? 2 : 3];
        return true;
      }
      if ((name == "setDepthTestEnable" || name == "setDepthWriteEnable" || name == "setColorWriteEnable" || name == "setAlphaWriteEnable") &&
          signature == "(Z)V")
      {
        const uint8_t idx = name == "setDepthTestEnable" ? 4 : name == "setDepthWriteEnable" ? 5 :
            name == "setColorWriteEnable"                                                    ? 6 :
                                                                                               7;
        fields[idx] = {static_cast<uint32_t>(values[1].bits != 0), Kind::INT};
        _top -= args;
        return true;
      }
      if ((name == "isDepthTestEnabled" || name == "isDepthWriteEnabled" || name == "isColorWriteEnabled" || name == "isAlphaWriteEnabled") &&
          signature == "()Z")
      {
        const uint8_t idx = name == "isDepthTestEnabled" ? 4 : name == "isDepthWriteEnabled" ? 5 :
            name == "isColorWriteEnabled"                                                    ? 6 :
                                                                                               7;
        _slots[_top - 1] = fields[idx];
        return true;
      }
      handled = false;
      return false;
    }

    if (owner == TEXTURE_2D_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "(Ljavax/microedition/m3g/Image2D;)V")
      {
        if (values[1].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        if (!instanceOf(values[1], IMAGE_2D)) [[unlikely]]
          return raiseException(ILLEGAL_ARG);
        fields[0] = values[1];
        fields[1] = {227u, Kind::INT};  // FUNC_MODULATE
        fields[2] = {0u, Kind::INT};
        fields[3] = {241u, Kind::INT};  // WRAP_REPEAT
        fields[4] = {241u, Kind::INT};  // WRAP_REPEAT
        fields[5] = {208u | (210u << 16), Kind::INT};
        _top -= args;
        return true;
      }
      if (name == "setImage" && signature == "(Ljavax/microedition/m3g/Image2D;)V")
      {
        if (values[1].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        fields[0] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getImage" && signature == "()Ljavax/microedition/m3g/Image2D;")
      {
        _slots[_top - 1] = fields[0];
        return true;
      }
      if (name == "setBlending" && signature == "(I)V")
      {
        fields[1] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getBlending" && signature == "()I")
      {
        _slots[_top - 1] = fields[1];
        return true;
      }
      if (name == "setBlendColor" && signature == "(I)V")
      {
        fields[2] = {values[1].bits & 0xffffffu, Kind::INT};
        _top -= args;
        return true;
      }
      if (name == "getBlendColor" && signature == "()I")
      {
        _slots[_top - 1] = fields[2];
        return true;
      }
      if (name == "setWrapping" && signature == "(II)V")
      {
        fields[3] = values[1];
        fields[4] = values[2];
        _top -= args;
        return true;
      }
      if ((name == "getWrappingS" || name == "getWrappingT") && signature == "()I")
      {
        _slots[_top - 1] = fields[name == "getWrappingS" ? 3 : 4];
        return true;
      }
      if (name == "setFiltering" && signature == "(II)V")
      {
        fields[5] = {(values[1].bits & 0xffffu) | ((values[2].bits & 0xffffu) << 16), Kind::INT};
        _top -= args;
        return true;
      }
      if ((name == "getLevelFilter" || name == "getImageFilter") && signature == "()I")
      {
        _slots[_top - 1] = {name == "getLevelFilter" ? (fields[5].bits & 0xffffu) : (fields[5].bits >> 16), Kind::INT};
        return true;
      }
      handled = false;
      return false;
    }

    if (owner == MATERIAL_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        fields[0] = {0x00333333u, Kind::INT};
        fields[1] = {0xffccccccu, Kind::INT};
        fields[2] = {0u, Kind::INT};
        fields[3] = {0u, Kind::INT};
        fields[4] = {0u, Kind::INT};
        fields[5] = {0u, Kind::INT};
        _top -= args;
        return true;
      }
      if (name == "setColor" && signature == "(II)V")
      {
        const uint32_t target = values[1].bits;
        if (target & 1024u)
          fields[0] = {values[2].bits & 0xffffffu, Kind::INT};
        if (target & 2048u)
          fields[1] = values[2];
        if (target & 4096u)
          fields[2] = {values[2].bits & 0xffffffu, Kind::INT};
        if (target & 8192u)
          fields[3] = {values[2].bits & 0xffffffu, Kind::INT};
        _top -= args;
        return true;
      }
      if (name == "getColor" && signature == "(I)I")
      {
        const uint32_t target = values[1].bits;
        const uint8_t idx = target == 1024u ? 0 : target == 2048u ? 1 :
            target == 4096u                                       ? 2 :
                                                                    3;
        _slots[_top - args] = fields[idx];
        _top -= args - 1;
        return true;
      }
      if (name == "setShininess" && signature == "(F)V")
      {
        fields[4] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getShininess" && signature == "()F")
      {
        _slots[_top - 1] = fields[4];
        return true;
      }
      if (name == "setVertexColorTrackingEnable" && signature == "(Z)V")
      {
        fields[5] = {static_cast<uint32_t>(values[1].bits != 0), Kind::INT};
        _top -= args;
        return true;
      }
      if (name == "isVertexColorTrackingEnabled" && signature == "()Z")
      {
        _slots[_top - 1] = fields[5];
        return true;
      }
      handled = false;
      return false;
    }

    if (owner == APPEARANCE_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        fields[0] = {0u, Kind::INT};
        for (uint8_t i = 1; i < 6; ++i)
          fields[i] = {0u, Kind::NIL};
        _top -= args;
        return true;
      }
      if (name == "setLayer" && signature == "(I)V")
      {
        fields[0] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getLayer" && signature == "()I")
      {
        _slots[_top - 1] = fields[0];
        return true;
      }
      if (name == "setPolygonMode" && signature == "(Ljavax/microedition/m3g/PolygonMode;)V")
      {
        fields[1] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getPolygonMode" && signature == "()Ljavax/microedition/m3g/PolygonMode;")
      {
        _slots[_top - 1] = fields[1];
        return true;
      }
      if (name == "setCompositingMode" && signature == "(Ljavax/microedition/m3g/CompositingMode;)V")
      {
        fields[2] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getCompositingMode" && signature == "()Ljavax/microedition/m3g/CompositingMode;")
      {
        _slots[_top - 1] = fields[2];
        return true;
      }
      if (name == "setFog" && signature == "(Ljavax/microedition/m3g/Fog;)V")
      {
        fields[3] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getFog" && signature == "()Ljavax/microedition/m3g/Fog;")
      {
        _slots[_top - 1] = fields[3];
        return true;
      }
      if (name == "setMaterial" && signature == "(Ljavax/microedition/m3g/Material;)V")
      {
        fields[4] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getMaterial" && signature == "()Ljavax/microedition/m3g/Material;")
      {
        _slots[_top - 1] = fields[4];
        return true;
      }
      if (name == "setTexture" && signature == "(ILjavax/microedition/m3g/Texture2D;)V")
      {
        if (values[1].bits >= 2) [[unlikely]]
          return raiseException(INDEX_OOB);
        if (values[1].bits == 0)
          fields[5] = values[2];
        _top -= args;
        return true;
      }
      if (name == "getTexture" && signature == "(I)Ljavax/microedition/m3g/Texture2D;")
      {
        if (values[1].bits >= 2) [[unlikely]]
          return raiseException(INDEX_OOB);
        _slots[_top - args] = values[1].bits == 0 ? fields[5] : Slot{0, Kind::NIL};
        _top -= args - 1;
        return true;
      }
      handled = false;
      return false;
    }

    if (owner == MESH_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" &&
          signature == "(Ljavax/microedition/m3g/VertexBuffer;Ljavax/microedition/m3g/IndexBuffer;Ljavax/microedition/m3g/Appearance;)V")
      {
        if (values[1].kind == Kind::NIL || values[2].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        if (!instanceOf(values[1], VERTEX_BUFFER_3D) || !instanceOf(values[2], INDEX_BUFFER_3D) ||
            (values[3].kind != Kind::NIL && !instanceOf(values[3], APPEARANCE_3D))) [[unlikely]]
          return raiseException(ILLEGAL_ARG);

        const Slot submeshes = _heap.allocateSlots(nullptr, INDEX_BUFFER_3D, 1);
        const Slot appearances = _heap.allocateSlots(nullptr, APPEARANCE_3D, 1);
        if (submeshes.kind != Kind::ARRAY || appearances.kind != Kind::ARRAY) [[unlikely]]
          return raiseException(OOM_ERROR);

        uint32_t cap = 0;
        Slot* sdata = _heap.references(submeshes, cap);
        Slot* adata = _heap.references(appearances, cap);
        fields = _heap.field(values[0], 0);
        if (!sdata || !adata || !fields) [[unlikely]]
          return false;

        sdata[0] = values[2];
        adata[0] = values[3];
        fields[0] = values[1];
        fields[1] = submeshes;
        fields[2] = appearances;
        fields[3] = {0u, Kind::NIL};
        fields[4] = {1u, Kind::INT};
        fields[5] = {0x3f800000u, Kind::INT};
        fields[6] = {0xffffffffu, Kind::INT};
        _top -= args;
        return true;
      }

      if (opcode == 0xb7 && name == "<init>" &&
          signature == "(Ljavax/microedition/m3g/VertexBuffer;[Ljavax/microedition/m3g/IndexBuffer;[Ljavax/microedition/m3g/Appearance;)V")
      {
        if (values[1].kind == Kind::NIL || values[2].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        if (!instanceOf(values[1], VERTEX_BUFFER_3D)) [[unlikely]]
          return raiseException(ILLEGAL_ARG);

        uint32_t count = 0;
        const Slot* src_sub = _heap.references(values[2], count);
        if (!src_sub || !count) [[unlikely]]
          return raiseException(ILLEGAL_ARG);

        uint32_t app_count = 0;
        const Slot* src_app = values[3].kind != Kind::NIL ? _heap.references(values[3], app_count) : nullptr;
        if (values[3].kind != Kind::NIL && (!src_app || app_count < count)) [[unlikely]]
          return raiseException(ILLEGAL_ARG);

        const Slot submeshes = _heap.allocateSlots(nullptr, INDEX_BUFFER_3D, count);
        const Slot appearances = _heap.allocateSlots(nullptr, APPEARANCE_3D, count);
        if (submeshes.kind != Kind::ARRAY || appearances.kind != Kind::ARRAY) [[unlikely]]
          return raiseException(OOM_ERROR);

        uint32_t cap = 0;
        Slot* sdata = _heap.references(submeshes, cap);
        Slot* adata = _heap.references(appearances, cap);
        src_sub = _heap.references(values[2], count);
        src_app = values[3].kind != Kind::NIL ? _heap.references(values[3], app_count) : nullptr;
        fields = _heap.field(values[0], 0);
        if (!sdata || !adata || !src_sub || !fields) [[unlikely]]
          return false;

        std::copy_n(src_sub, count, sdata);
        if (src_app)
          std::copy_n(src_app, count, adata);
        else
          std::fill_n(adata, count, Slot{0u, Kind::NIL});

        fields[0] = values[1];
        fields[1] = submeshes;
        fields[2] = appearances;
        fields[3] = {0u, Kind::NIL};
        fields[4] = {1u, Kind::INT};
        fields[5] = {0x3f800000u, Kind::INT};
        fields[6] = {0xffffffffu, Kind::INT};
        _top -= args;
        return true;
      }

      if (name == "getVertexBuffer" && signature == "()Ljavax/microedition/m3g/VertexBuffer;")
      {
        _slots[_top - 1] = fields[0];
        return true;
      }

      if (name == "getSubmeshCount" && signature == "()I")
      {
        uint32_t count = 0;
        _heap.references(fields[1], count);
        _slots[_top - 1] = {count, Kind::INT};
        return true;
      }

      if (name == "getIndexBuffer" && signature == "(I)Ljavax/microedition/m3g/IndexBuffer;")
      {
        uint32_t count = 0;
        const Slot* sdata = _heap.references(fields[1], count);
        if (!sdata || values[1].bits >= count) [[unlikely]]
          return raiseException(INDEX_OOB);
        _slots[_top - args] = sdata[values[1].bits];
        _top -= args - 1;
        return true;
      }

      if (name == "getAppearance" && signature == "(I)Ljavax/microedition/m3g/Appearance;")
      {
        uint32_t count = 0;
        const Slot* adata = _heap.references(fields[2], count);
        if (!adata || values[1].bits >= count) [[unlikely]]
          return raiseException(INDEX_OOB);
        _slots[_top - args] = adata[values[1].bits];
        _top -= args - 1;
        return true;
      }

      if (name == "setAppearance" && signature == "(ILjavax/microedition/m3g/Appearance;)V")
      {
        uint32_t count = 0;
        Slot* adata = _heap.references(fields[2], count);
        if (!adata || values[1].bits >= count) [[unlikely]]
          return raiseException(INDEX_OOB);
        adata[values[1].bits] = values[2];
        _top -= args;
        return true;
      }

      if (name == "setRenderingEnable" && signature == "(Z)V")
      {
        fields[4] = {static_cast<uint32_t>(values[1].bits != 0), Kind::INT};
        _top -= args;
        return true;
      }
      if (name == "isRenderingEnabled" && signature == "()Z")
      {
        _slots[_top - 1] = fields[4];
        return true;
      }
      if (name == "setAlphaFactor" && signature == "(F)V")
      {
        fields[5] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getAlphaFactor" && signature == "()F")
      {
        _slots[_top - 1] = fields[5];
        return true;
      }
      if (name == "setScope" && signature == "(I)V")
      {
        fields[6] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getScope" && signature == "()I")
      {
        _slots[_top - 1] = fields[6];
        return true;
      }

      handled = false;
      return false;
    }

    if (owner == GROUP_3D || owner == WORLD_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        fields[0] = {0u, Kind::NIL};
        fields[1] = {0u, Kind::INT};
        fields[2] = {0u, Kind::NIL};
        fields[3] = {1u, Kind::INT};
        fields[4] = {0x3f800000u, Kind::INT};
        fields[5] = {0xffffffffu, Kind::INT};
        if (owner == WORLD_3D)
        {
          fields[6] = {0u, Kind::NIL};
          fields[7] = {0u, Kind::NIL};
        }
        _top -= args;
        return true;
      }

      if (name == "addChild" && signature == "(Ljavax/microedition/m3g/Node;)V")
      {
        if (values[1].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        if (!instanceOf(values[1], NODE_3D)) [[unlikely]]
          return raiseException(ILLEGAL_ARG);

        uint32_t count = fields[1].bits;
        uint32_t cap = 0;
        Slot* data = fields[0].kind == Kind::ARRAY ? _heap.references(fields[0], cap) : nullptr;
        if (!data || count >= cap)
        {
          const uint32_t next_cap = cap ? cap * 2u : 8u;
          if (!resizeReferences(fields[0], count, next_cap)) [[unlikely]]
            return raiseException(OOM_ERROR);
          fields = _heap.field(values[0], 0);
          if (!fields) [[unlikely]]
            return false;
          data = _heap.references(fields[0], cap);
          if (!data) [[unlikely]]
            return false;
        }
        data[count] = values[1];
        fields[1].bits = count + 1u;
        _top -= args;
        return true;
      }

      if (name == "removeChild" && signature == "(Ljavax/microedition/m3g/Node;)V")
      {
        if (values[1].kind != Kind::NIL && fields[0].kind == Kind::ARRAY)
        {
          uint32_t cap = 0;
          Slot* data = _heap.references(fields[0], cap);
          const uint32_t count = fields[1].bits;
          if (data)
          {
            for (uint32_t i = 0; i < count; ++i)
            {
              if (data[i].kind == values[1].kind && data[i].bits == values[1].bits)
              {
                for (uint32_t j = i + 1; j < count; ++j)
                  data[j - 1] = data[j];
                data[count - 1] = {0u, Kind::NIL};
                fields[1].bits = count - 1u;
                break;
              }
            }
          }
        }
        _top -= args;
        return true;
      }

      if (name == "getChildCount" && signature == "()I")
      {
        _slots[_top - 1] = fields[1];
        return true;
      }

      if (name == "getChild" && signature == "(I)Ljavax/microedition/m3g/Node;")
      {
        uint32_t cap = 0;
        const Slot* data = fields[0].kind == Kind::ARRAY ? _heap.references(fields[0], cap) : nullptr;
        if (!data || values[1].bits >= fields[1].bits) [[unlikely]]
          return raiseException(INDEX_OOB);
        _slots[_top - args] = data[values[1].bits];
        _top -= args - 1;
        return true;
      }

      if (owner == WORLD_3D)
      {
        if (name == "setActiveCamera" && signature == "(Ljavax/microedition/m3g/Camera;)V")
        {
          if (values[1].kind != Kind::NIL && !instanceOf(values[1], CAMERA_3D)) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          fields[6] = values[1];
          _top -= args;
          return true;
        }
        if (name == "getActiveCamera" && signature == "()Ljavax/microedition/m3g/Camera;")
        {
          _slots[_top - 1] = fields[6];
          return true;
        }
        if (name == "setBackground" && signature == "(Ljavax/microedition/m3g/Background;)V")
        {
          if (values[1].kind != Kind::NIL && !instanceOf(values[1], BACKGROUND_3D)) [[unlikely]]
            return raiseException(ILLEGAL_ARG);
          fields[7] = values[1];
          _top -= args;
          return true;
        }
        if (name == "getBackground" && signature == "()Ljavax/microedition/m3g/Background;")
        {
          _slots[_top - 1] = fields[7];
          return true;
        }
      }

      handled = false;
      return false;
    }

    if (owner == FOG_3D)
    {
      handled = true;
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        fields[0] = {81u, Kind::INT};        // LINEAR
        fields[1] = {0u, Kind::INT};         // black
        fields[2] = {0x3f800000u, Kind::INT};  // density = 1.0f
        fields[3] = {0u, Kind::INT};         // near = 0.0f
        fields[4] = {0x3f800000u, Kind::INT};  // far = 1.0f
        _top -= args;
        return true;
      }
      if (name == "setMode" && signature == "(I)V")
      {
        fields[0] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getMode" && signature == "()I")
      {
        _slots[_top - 1] = fields[0];
        return true;
      }
      if (name == "setColor" && signature == "(I)V")
      {
        fields[1] = {values[1].bits & 0xffffffu, Kind::INT};
        _top -= args;
        return true;
      }
      if (name == "getColor" && signature == "()I")
      {
        _slots[_top - 1] = fields[1];
        return true;
      }
      if (name == "setDensity" && signature == "(F)V")
      {
        fields[2] = values[1];
        _top -= args;
        return true;
      }
      if (name == "getDensity" && signature == "()F")
      {
        _slots[_top - 1] = fields[2];
        return true;
      }
      if (name == "setLinear" && signature == "(FF)V")
      {
        fields[3] = values[1];
        fields[4] = values[2];
        _top -= args;
        return true;
      }
      if ((name == "getNearDistance" || name == "getFarDistance") && signature == "()F")
      {
        _slots[_top - 1] = fields[name == "getNearDistance" ? 3 : 4];
        return true;
      }
      handled = false;
      return false;
    }

    return false;
  }
}  // namespace pixeler::jme
