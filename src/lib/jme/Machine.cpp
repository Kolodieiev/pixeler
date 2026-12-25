#include "Machine.h"

#include <sys/time.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>

#include "Diagnostics.h"
#include "config/config.hpp"
#include "config/jme_input_config.hpp"
#include "driver/graphics/DisplayWrapper.h"
#include "lib/audio/decoder/amr_decoder/AmrDecoder.h"
#include "lib/synth/SynthGenerator.h"
#include "manager/res/PngLoader.h"

namespace pixeler::jme
{
  static constexpr int8_t KEY_CODES[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '*', '#', -6, -7};
  static constexpr uint8_t GAME_ACTIONS[] = {0, 9, 1, 10, 2, 8, 5, 11, 6, 12};
  static constexpr std::string_view MIDLET = "javax/microedition/midlet/MIDlet";
  static constexpr std::string_view CANVAS = "javax/microedition/lcdui/Canvas";
  static constexpr std::string_view FULL_CANVAS = "com/nokia/mid/ui/FullCanvas";
  static constexpr std::string_view RUNTIME = "java/lang/Runtime";
  static constexpr uint16_t COMMAND_HEIGHT = 16;
  static constexpr std::string_view GAME_CANVAS = "javax/microedition/lcdui/game/GameCanvas";
  static constexpr std::string_view DISPLAY_CLASS = "javax/microedition/lcdui/Display";
  static constexpr std::string_view DISPLAYABLE = "javax/microedition/lcdui/Displayable";
  static constexpr std::string_view GRAPHICS = "javax/microedition/lcdui/Graphics";
  static constexpr std::string_view DIRECT_GRAPHICS = "com/nokia/mid/ui/DirectGraphics";
  static constexpr std::string_view DIRECT_UTILS = "com/nokia/mid/ui/DirectUtils";
  static constexpr std::string_view DEVICE_CONTROL = "com/nokia/mid/ui/DeviceControl";
  static constexpr std::string_view FONT = "javax/microedition/lcdui/Font";
  static constexpr std::string_view COMMAND = "javax/microedition/lcdui/Command";
  static constexpr std::string_view COMMAND_ACTION = "(Ljavax/microedition/lcdui/Command;Ljavax/microedition/lcdui/Displayable;)V";
  static constexpr std::string_view IMAGE_CLASS = "javax/microedition/lcdui/Image";
  static constexpr std::string_view SYSTEM_CLASS = "java/lang/System";
  static constexpr std::string_view MEDIA_MANAGER = "javax/microedition/media/Manager";
  static constexpr std::string_view MEDIA_CONTROLLABLE = "javax/microedition/media/Controllable";
  static constexpr std::string_view PLAYER = "javax/microedition/media/Player";
  static constexpr std::string_view VOLUME_CONTROL = "javax/microedition/media/control/VolumeControl";
  static constexpr std::string_view PLAYER_UPDATE = "(Ljavax/microedition/media/Player;Ljava/lang/String;Ljava/lang/Object;)V";
  static constexpr std::string_view OBJECT_CLASS = "java/lang/Object";
  static constexpr std::string_view STRING_CLASS = "java/lang/String";
  static constexpr std::string_view STRING_BUFFER = "java/lang/StringBuffer";
  static constexpr std::string_view MATH = "java/lang/Math";
  static constexpr std::string_view INPUT_STREAM = "java/io/InputStream";
  static constexpr std::string_view DATA_INPUT = "java/io/DataInputStream";
  static constexpr std::string_view DATA_INPUT_INTERFACE = "java/io/DataInput";
  static constexpr std::string_view BYTE_INPUT = "java/io/ByteArrayInputStream";
  static constexpr std::string_view OUTPUT_STREAM = "java/io/OutputStream";
  static constexpr std::string_view PRINT_STREAM = "java/io/PrintStream";
  static constexpr std::string_view DATA_OUTPUT = "java/io/DataOutputStream";
  static constexpr std::string_view DATA_OUTPUT_INTERFACE = "java/io/DataOutput";
  static constexpr std::string_view BYTE_OUTPUT = "java/io/ByteArrayOutputStream";
  static constexpr std::string_view VECTOR = "java/util/Vector";
  static constexpr std::string_view HASHTABLE = "java/util/Hashtable";
  static constexpr std::string_view ENUMERATION = "java/util/Enumeration";
  static constexpr std::string_view HASHTABLE_ENUMERATION = "pixeler/jme/HashtableEnumeration";
  static constexpr std::string_view RANDOM = "java/util/Random";
  static constexpr std::string_view INTEGER = "java/lang/Integer";
  static constexpr std::string_view BYTE = "java/lang/Byte";
  static constexpr std::string_view LONG = "java/lang/Long";
  static constexpr std::string_view SHORT = "java/lang/Short";
  static constexpr std::string_view TIMER = "java/util/Timer";
  static constexpr std::string_view TIMER_TASK = "java/util/TimerTask";
  static constexpr std::string_view THREAD = "java/lang/Thread";
  static constexpr std::string_view RUNNABLE = "java/lang/Runnable";
  static constexpr std::string_view THROWABLE = "java/lang/Throwable";
  static constexpr std::string_view RECORD_STORE = "javax/microedition/rms/RecordStore";
  static constexpr std::string_view RECORD_ENUMERATION = "javax/microedition/rms/RecordEnumeration";
  static constexpr std::string_view RMS_ENUMERATION = "pixeler/jme/RecordEnumeration";
  static constexpr std::string_view STORE_EXCEPTION = "javax/microedition/rms/RecordStoreException";
  static constexpr std::string_view NULL_POINTER = "java/lang/NullPointerException";
  static constexpr std::string_view BLUETOOTH_UUID = "javax/bluetooth/UUID";
  static constexpr std::string_view BLUETOOTH_LOCAL = "javax/bluetooth/LocalDevice";
  static constexpr std::string_view BLUETOOTH_AGENT = "javax/bluetooth/DiscoveryAgent";
  static constexpr std::string_view BLUETOOTH_REMOTE = "javax/bluetooth/RemoteDevice";
  static constexpr std::string_view BLUETOOTH_DEVICE_CLASS = "javax/bluetooth/DeviceClass";
  static constexpr std::string_view BLUETOOTH_SERVICE = "javax/bluetooth/ServiceRecord";
  static constexpr std::string_view BLUETOOTH_NOTIFIER = "javax/bluetooth/L2CAPConnectionNotifier";
  static constexpr std::string_view BLUETOOTH_CHANNEL = "javax/bluetooth/L2CAPConnection";
  static constexpr std::string_view GRAPHICS_3D = "javax/microedition/m3g/Graphics3D";
  static constexpr std::string_view BACKGROUND_3D = "javax/microedition/m3g/Background";
  static constexpr std::string_view IMAGE_2D = "javax/microedition/m3g/Image2D";
  static constexpr uint32_t IMAGE_2D_RGB = 99;
  static constexpr uint32_t IMAGE_2D_RGBA = 100;
  static constexpr uint32_t BACKGROUND_BORDER = 32;
  static constexpr uint32_t BACKGROUND_REPEAT = 33;
  static constexpr std::string_view CAMERA_3D = "javax/microedition/m3g/Camera";
  static constexpr std::string_view LIGHT_3D = "javax/microedition/m3g/Light";
  static constexpr std::string_view TRANSFORM_3D = "javax/microedition/m3g/Transform";
  static constexpr std::string_view OBJECT_3D = "javax/microedition/m3g/Object3D";
  static constexpr std::string_view TRANSFORMABLE_3D = "javax/microedition/m3g/Transformable";
  static constexpr std::string_view NODE_3D = "javax/microedition/m3g/Node";
  static constexpr std::string_view VERTEX_ARRAY_3D = "javax/microedition/m3g/VertexArray";
  static constexpr std::string_view VERTEX_BUFFER_3D = "javax/microedition/m3g/VertexBuffer";
  static constexpr std::string_view INDEX_BUFFER_3D = "javax/microedition/m3g/IndexBuffer";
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
  static constexpr float RADIANS_PER_DEGREE_3D = 0.017453292519943295f;
  static constexpr uint8_t OP_GETFIELD_Q = 0xd0;
  static constexpr uint8_t OP_PUTFIELD_Q = 0xd1;
  static constexpr uint8_t OP_GETSTATIC_Q = 0xd2;
  static constexpr uint8_t OP_PUTSTATIC_Q = 0xd3;
  static constexpr uint8_t OP_LDC_INT_Q = 0xd4;
  static constexpr uint8_t OP_LDC_INT_W_Q = 0xd5;
  static constexpr uint8_t OP_NEW_Q = 0xd6;
  static constexpr uint8_t OP_INVOKESTATIC_Q = 0xd7;
  static constexpr uint8_t OP_INVOKESPECIAL_Q = 0xd8;
  static constexpr uint8_t OP_INVOKEVIRTUAL_Q = 0xd9;
  static constexpr uint8_t OP_GRAPHICS_Q = 0xda;
  static constexpr uint8_t OP_NATIVE_VIRTUAL_Q = 0xdb;
  static constexpr uint8_t OP_NATIVE_STATIC_Q = 0xdc;
  static constexpr uint8_t OP_CHECKCAST_Q = 0xdd;
  static constexpr uint8_t OP_INSTANCEOF_Q = 0xde;
  static constexpr uint8_t OP_LDC2_W_Q = 0xdf;
  static constexpr uint8_t UNQUICKEN[16] = {
      0xb4, 0xb5, 0xb2, 0xb3, 0x12, 0x13, 0xbb, 0xb8, 0xb7, 0xb6, 0xb6, 0xb6, 0xb8, 0xc0, 0xc1, 0x14};

  enum class ResolvedTag : uint8_t
  {
    NONE,
    FIELD_INSTANCE,
    FIELD_STATIC,
    INT_CONST,
    WIDE_CONST,
    NEW_CLASS,
    DIRECT_METHOD,
    VIRTUAL_METHOD,
    GRAPHICS_OP,
    NATIVE_OP,
    TYPE_CHECK
  };

  enum class NativeQuickOp : uint8_t
  {
    NONE,
    VECTOR_SIZE,
    VECTOR_IS_EMPTY,
    VECTOR_ELEMENT_AT,
    STRING_LENGTH,
    STRING_CHAR_AT,
    DATA_READ_1,
    DATA_READ_BYTE,
    DATA_READ_UBYTE,
    DATA_READ_BOOL,
    DATA_READ_SHORT,
    DATA_READ_USHORT,
    DATA_READ_CHAR,
    DATA_READ_INT,
    STREAM_READ_1,
    RANDOM_NEXT_INT_0,
    RANDOM_NEXT_INT_1,
    CANVAS_GET_WIDTH,
    CANVAS_GET_HEIGHT,
    IMAGE_GET_WIDTH,
    IMAGE_GET_HEIGHT,
    MATH_ABS_I,
    MATH_MIN_I,
    MATH_MAX_I,
    THREAD_YIELD
  };

  struct ResolvedEntry
  {
    void* target{nullptr};
    const LoadedClass* cached_class{nullptr};
    uint32_t aux{0};
    uint16_t extra{0};
    ResolvedTag tag{ResolvedTag::NONE};
    uint8_t width{0};
  };

  struct MethodInfo
  {
    const ClassFile* owner{nullptr};
    ResolvedEntry* resolved_pool{nullptr};
    const uint8_t* code{nullptr};
    const uint8_t* boundaries{nullptr};
    std::string_view name;
    std::string_view result;
    MethodCode method_code{};
    uint16_t args{0};
    bool is_clinit{false};
    bool is_synchronized{false};
    bool is_static{false};
  };

  static constexpr auto OPCODE_SIZES = []
  {
    std::array<uint8_t, 256> sizes{};
    for (uint32_t op = 0; op < sizes.size(); ++op)
    {
      const bool array = (op >= 0x2e && op <= 0x35) || (op >= 0x4f && op <= 0x56) || op == 0xbe;
      if (op <= 0x0f || (op >= 0x1a && op <= 0x2d) || (op >= 0x3b && op <= 0x4e) ||
          array || (op >= 0x57 && op <= 0x5f) || (op >= 0x91 && op <= 0x93) ||
          (op >= 0xac && op <= 0xb1) || op == 0xbf ||
          (op >= 0x60 && op <= 0x75 && (op & 3) <= 1) || (op >= 0x78 && op <= 0x83) ||
          op == 0x62 || op == 0x66 || op == 0x6a || op == 0x6e || op == 0x72 || op == 0x76 ||
          op == 0x85 || op == 0x86 || op == 0x87 || op == 0x88 || op == 0x8b || op == 0x8e ||
          (op >= 0x94 && op <= 0x96) || op == 0xc2 || op == 0xc3)
        sizes[op] = 1;
      else if (op == 0x10 || op == 0x12 || (op >= 0x15 && op <= 0x19) ||
               (op >= 0x36 && op <= 0x3a) || op == 0xbc || op == OP_LDC_INT_Q)
        sizes[op] = 2;
      else if (op == 0x11 || op == 0x13 || op == 0x14 || op == 0x84 || (op >= 0x99 && op <= 0xa7) ||
               (op >= 0xb2 && op <= 0xb8) || op == 0xbb || op == 0xbd || op == 0xc0 || op == 0xc1 || op == 0xc6 || op == 0xc7 ||
               (op >= OP_GETFIELD_Q && op <= OP_PUTSTATIC_Q) || (op >= OP_LDC_INT_W_Q && op <= OP_LDC2_W_Q))
        sizes[op] = 3;
      else if (op == 0xc5)
        sizes[op] = 4;
      else if (op == 0xb9)
        sizes[op] = 5;
    }
    return sizes;
  }();
  static constexpr auto FAST_LOCAL_OPS = []
  {
    std::array<uint8_t, 256> ops{};
    for (uint8_t i = 0; i < 4; ++i)
    {
      ops[0x1a + i] = 0x80 | i;
      ops[0x2a + i] = 0x88 | i;
      ops[0x3b + i] = 0x84 | i;
      ops[0x4b + i] = 0x8c | i;
    }
    ops[0x15] = 0x90;
    ops[0x19] = 0x98;
    ops[0x36] = 0x94;
    ops[0x3a] = 0x9c;
    return ops;
  }();

  static std::string_view exceptionParent(std::string_view name)
  {
    if (name == STORE_EXCEPTION)
      return "java/lang/Exception";
    if (name == "javax/microedition/rms/RecordStoreNotFoundException" ||
        name == "javax/microedition/rms/RecordStoreNotOpenException" ||
        name == "javax/microedition/rms/RecordStoreFullException" ||
        name == "javax/microedition/rms/InvalidRecordIDException")
      return STORE_EXCEPTION;
    if (name == "java/lang/ArrayIndexOutOfBoundsException")
      return "java/lang/IndexOutOfBoundsException";
    if (name == "java/lang/StringIndexOutOfBoundsException")
      return "java/lang/IndexOutOfBoundsException";
    if (name == "java/io/EOFException" || name == "java/io/UTFDataFormatException" || name == "java/io/UnsupportedEncodingException" ||
        name == "javax/microedition/io/ConnectionNotFoundException" || name == "javax/bluetooth/BluetoothStateException")
      return "java/io/IOException";
    if (name == "java/lang/InterruptedException" || name == "java/lang/ClassNotFoundException")
      return "java/lang/Exception";
    if (name == "java/lang/NumberFormatException" || name == "java/lang/IllegalThreadStateException")
      return "java/lang/IllegalArgumentException";
    if (name == NULL_POINTER || name == "java/lang/IllegalArgumentException" || name == "java/lang/IllegalStateException" ||
        name == "java/lang/IllegalMonitorStateException" || name == "java/lang/IndexOutOfBoundsException" ||
        name == "java/lang/ClassCastException" || name == "java/lang/ArithmeticException" ||
        name == "java/lang/NegativeArraySizeException" || name == "java/lang/ArrayStoreException" ||
        name == "java/lang/SecurityException" || name == "java/lang/UnsupportedOperationException" ||
        name == "java/util/NoSuchElementException")
      return "java/lang/RuntimeException";
    if (name == "java/lang/RuntimeException" || name == "java/io/IOException" || name == "javax/microedition/media/MediaException")
      return "java/lang/Exception";
    if (name == "java/lang/OutOfMemoryError" || name == "java/lang/NoClassDefFoundError")
      return "java/lang/Error";
    if (name == "java/lang/Exception" || name == "java/lang/Error")
      return THROWABLE;

    return {};
  }

  static uint8_t nativeFields(std::string_view name)
  {
    if (name == TRANSFORM_3D)
      return 16;
    if (name == VERTEX_BUFFER_3D)
      return 14;
    if (name == GRAPHICS_3D)
      return 11;
    if (name == BACKGROUND_3D)
      return 10;
    if (name == COMPOSITING_MODE_3D || name == WORLD_3D)
      return 8;
    if (name == MESH_3D)
      return 7;
    if (name == POLYGON_MODE_3D || name == TEXTURE_2D_3D || name == MATERIAL_3D || name == APPEARANCE_3D || name == GROUP_3D)
      return 6;
    if (name == CAMERA_3D || name == RMS_ENUMERATION || name == FOG_3D)
      return 5;
    if (name == VERTEX_ARRAY_3D)
      return 4;
    if (name == LIGHT_3D || name == TRIANGLE_STRIP_3D)
      return 3;
    if (name == PLAYER)
      return 12;
    if (name == BYTE_INPUT)
      return 4;
    if (name == VECTOR || name == COMMAND || name == THREAD || name == FULL_CANVAS || name == HASHTABLE_ENUMERATION || name == RECORD_STORE)
      return 3;
    if (name == IMAGE_2D || name == HASHTABLE || name == RANDOM || name == STRING_BUFFER || name == INPUT_STREAM || name == BLUETOOTH_SERVICE || name == BLUETOOTH_CHANNEL ||
        name == BYTE_OUTPUT || name == LONG)
      return 2;
    if (name == TIMER || name == TIMER_TASK || name == INTEGER || name == BYTE || name == SHORT || name == DATA_INPUT || name == OUTPUT_STREAM ||
        name == DATA_OUTPUT || name == STRING_CLASS || name == "java/lang/Class" || name == THROWABLE ||
        name == VOLUME_CONTROL || name == BLUETOOTH_UUID || name == BLUETOOTH_LOCAL || name == BLUETOOTH_AGENT ||
        name == BLUETOOTH_REMOTE || name == BLUETOOTH_DEVICE_CLASS || name == BLUETOOTH_NOTIFIER || name == RUNTIME ||
        !exceptionParent(name).empty())
      return 1;

    return 0;
  }

  struct LoadedClass
  {
    std::unique_ptr<ClassFile> file;
    const ClassFile* source{nullptr};
    String native_name;
    std::string_view name;
    LoadedClass* parent{nullptr};
    std::unique_ptr<Slot[], ReleaseBuffer> fields;
    std::unique_ptr<ResolvedEntry[], ReleaseBuffer> resolved_pool;
    uint32_t instance_size{0};
    uint32_t own_fields{0};
    uint32_t field_slots{0};
    const void* init_owner{nullptr};
    uint16_t pool_size{0};
    bool initialized{false};
    bool initializing{false};
    bool initialization_failed{false};
  };

  static bool derives(const LoadedClass* type, std::string_view name)
  {
    for (; type; type = type->parent)
    {
      if (!type->source)
      {
        for (auto parent = exceptionParent(type->name); !parent.empty(); parent = exceptionParent(parent))
          if (parent == name)
            return true;

        return type->name == name || (type->name == FULL_CANVAS && (name == CANVAS || name == DISPLAYABLE)) ||
            (name == RUNNABLE && (type->name == THREAD || type->name == TIMER_TASK)) ||
            (name == ENUMERATION && type->name == HASHTABLE_ENUMERATION) ||
            (name == RECORD_ENUMERATION && type->name == RMS_ENUMERATION) ||
            (name == INPUT_STREAM && (type->name == DATA_INPUT || type->name == BYTE_INPUT)) ||
            (name == OUTPUT_STREAM && (type->name == DATA_OUTPUT || type->name == BYTE_OUTPUT)) ||
            (name == DATA_INPUT_INTERFACE && type->name == DATA_INPUT) ||
            (name == DATA_OUTPUT_INTERFACE && type->name == DATA_OUTPUT) ||
            (name == "javax/microedition/io/Connection" && (type->name == BLUETOOTH_NOTIFIER || type->name == BLUETOOTH_CHANNEL)) ||
            (name == MEDIA_CONTROLLABLE && type->name == PLAYER) ||
            (name == "javax/microedition/media/Control" && type->name == VOLUME_CONTROL) ||
            (name == INDEX_BUFFER_3D && type->name == TRIANGLE_STRIP_3D) ||
            (name == GROUP_3D && type->name == WORLD_3D) ||
            (name == NODE_3D && (type->name == CAMERA_3D || type->name == LIGHT_3D || type->name == MESH_3D || type->name == GROUP_3D || type->name == WORLD_3D)) ||
            (name == TRANSFORMABLE_3D && (type->name == CAMERA_3D || type->name == LIGHT_3D || type->name == TEXTURE_2D_3D || type->name == MESH_3D || type->name == GROUP_3D || type->name == WORLD_3D)) ||
            (name == OBJECT_3D && type->name.size() > 23 && type->name.substr(0, 23) == "javax/microedition/m3g/" &&
             type->name != GRAPHICS_3D && type->name != TRANSFORM_3D);
      }

      const ClassFile& file = *type->source;
      if (type->name == name || file.getParent() == name)
        return true;
      if (file.implements(name) && name != GAME_CANVAS && name != CANVAS && name != MIDLET && !nativeFields(name))
        return true;
      if (file.getParent() == CANVAS && name == DISPLAYABLE)
        return true;
      if (file.getParent() == GAME_CANVAS && (name == CANVAS || name == DISPLAYABLE))
        return true;
    }
    return false;
  }

  const ClassFile* Machine::lookup(const LoadedClass* type, std::string_view name, std::string_view signature, MethodCode& code)
  {
    if (!type || !type->source)
    {
      code = {};
      return nullptr;
    }

    const uintptr_t hash = (reinterpret_cast<uintptr_t>(type) >> 3) ^
        (reinterpret_cast<uintptr_t>(name.data()) >> 2) ^
        (reinterpret_cast<uintptr_t>(signature.data()) >> 2);
    MethodCache& cached = _method_cache[hash & (std::size(_method_cache) - 1)];
    if (cached.type == type &&
        (cached.name.data() == name.data() ? cached.name.size() == name.size() : cached.name == name) &&
        (cached.signature.data() == signature.data() ? cached.signature.size() == signature.size() : cached.signature == signature))
    {
      code = cached.code;
      return cached.owner;
    }

    const LoadedClass* target = type;
    const ClassFile* owner = nullptr;
    code = {};
    for (; type && type->source; type = type->parent)
    {
      code = type->source->findMethod(name, signature);
      if (code.declared)
      {
        owner = type->source;
        break;
      }
      if (name == "<init>")
        break;
    }
    cached = {target, owner, name, signature, code};
    return owner;
  }

  enum class StreamOp : uint8_t
  {
    NONE,
    READ_ARRAY,
    READ_FULL,
    SKIP,
    SKIP_BYTES,
    READ_BOOL,
    READ_BYTE,
    READ_UBYTE,
    READ_SHORT,
    READ_USHORT,
    READ_CHAR,
    READ_INT,
    READ_LONG,
    READ_UTF_LEN,
    READ_UTF_DATA,
    WRITE_ARRAY,
    WRITE_VALUE
  };

  struct Machine::Frame
  {
    const ClassFile* owner;
    ResolvedEntry* resolved_pool{nullptr};
    std::string_view name;
    MethodCode code;
    const uint8_t* boundaries{nullptr};
    std::unique_ptr<uint8_t[], ReleaseBuffer> fallback_boundaries;
    Slot monitor{};
    Slot image_stream{};
    Slot image_buffer{};
    Slot media_mime{};
    Slot stream_object{};
    Slot stream_buffer{};
    Slot object_string{};
    uint64_t stream_value{0};
    uint32_t pc;
    uint32_t image_size{0};
    uint32_t image_chunk{8};
    uint32_t stream_offset{0};
    uint32_t stream_remaining{0};
    uint32_t stream_done{0};
    uint32_t object_hash{0};
    std::string_view result;
    uint16_t base;
    uint16_t stack;
    uint16_t limit;
    uint16_t args{0};
    uint16_t fallback_capacity{0};
    uint16_t instruction;
    StreamOp stream_op{StreamOp::NONE};
    bool is_clinit{false};
    bool monitor_acquired{false};
    bool image_pending{false};
    bool image_waiting{false};
    bool media_pending{false};
    bool stream_waiting{false};
    bool object_pending{false};
    bool object_ready{false};
    bool append_pending{false};
  };

  struct Machine::Worker
  {
    std::unique_ptr<Frame[]> frames;
    std::unique_ptr<Slot[], ReleaseBuffer> slots;
    Slot owner{};
    Slot receiver{};
    Slot blocked{};
    Slot thread{};
    WaitState wait{};
    uint64_t wake{0};
    uint64_t pace_until{0};
    uint64_t period{0};
    uint64_t next_run{0};
    uint16_t top{0};
    uint16_t depth{0};
    bool timer{false};
    bool fixed_rate{false};
    bool cancelled{false};
    bool interrupted{false};
    bool sleeping{false};
    bool interrupt_exception{false};
    bool bluetooth_callback{false};
    bool inquiry_callback{false};
  };

  static bool arrayAccess(uint8_t op)
  {
    return (op >= 0x2e && op <= 0x35) || (op >= 0x4f && op <= 0x56) || op == 0xbe;
  }

  static uint8_t instructionSize(uint8_t op)
  {
    return OPCODE_SIZES[op];
  }

  static uint32_t big32(const uint8_t* p)
  {
    return (static_cast<uint32_t>(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
  }

  /**
   * @brief Визначає довжину інструкції wide та перевіряє її вкладений opcode.
   *
   * @param code Байткод методу.
   * @param pc Позиція інструкції wide.
   * @return Довжина інструкції або нуль для непідтримуваної чи обрізаної інструкції.
   */
  static uint8_t wideSize(const MethodCode& code, uint32_t pc)
  {
    if (code.size - pc < 2)
      return 0;
    const uint8_t op = code.bytes[pc + 1];
    const uint8_t length = op == 0x84                              ? 6 :
        ((op >= 0x15 && op <= 0x19) || (op >= 0x36 && op <= 0x3a)) ? 4 :
                                                                     0;
    return length && code.size - pc >= length ? length : 0;
  }

  static uint32_t switchSize(const MethodCode& code, uint32_t pc)
  {
    const bool dense = code.bytes[pc] == 0xaa;
    const uint32_t start = (pc + 4u) & ~3u;
    const uint32_t entries = start + (dense ? 12 : 8);
    if (entries > code.size)
      return 0;

    const uint8_t* table = code.bytes + start;
    if (dense)
    {
      const uint32_t low = big32(table + 4);
      const uint32_t high = big32(table + 8);
      if (static_cast<int32_t>(high) < static_cast<int32_t>(low) || high - low >= (code.size - entries) / 4)
        return 0;

      return entries - pc + (high - low + 1) * 4;
    }

    const uint32_t count = big32(table + 4);
    if (count > (code.size - entries) / 8)
      return 0;

    for (uint32_t i = 1; i < count; ++i)
      if (static_cast<int32_t>(big32(table + i * 8)) >= static_cast<int32_t>(big32(table + i * 8 + 8)))
        return 0;

    return entries - pc + count * 8;
  }

  Machine::Machine(const JarArchive& jar, const ClassFile& main_class, uint32_t heap_bytes)
      : _jar{jar}, _main{main_class}, _heap{heap_bytes} {}
  Machine::~Machine()
  {
    for (const QuickSite& site : _quickened_sites)
      *site.ptr = site.original;
  }

  static uint32_t hashName(std::string_view name)
  {
    uint32_t h = 2166136261u;
    for (const char ch : name)
      h = (h ^ static_cast<uint8_t>(ch)) * 16777619u;
    return h;
  }

  ResolvedEntry* Machine::resolvedPool(const ClassFile* owner)
  {
    if (!owner)
      return nullptr;

    for (const auto& item : _classes)
    {
      if (item->source != owner)
        continue;

      if (!item->resolved_pool)
      {
        const uint16_t count = owner->poolCount();
        if (!count)
          return nullptr;

        const size_t pool_bytes = static_cast<size_t>(count) * sizeof(ResolvedEntry);
        const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
        ResolvedEntry* entries = nullptr;
        if (heap_caps_get_free_size(caps) > INTERNAL_RAM_RESERVE + pool_bytes)
        {
          entries = static_cast<ResolvedEntry*>(heap_caps_malloc(pool_bytes, caps));
          if (entries)
            std::memset(entries, 0, pool_bytes);
        }
        if (!entries)
          entries = static_cast<ResolvedEntry*>(ps_calloc(count, sizeof(ResolvedEntry)));
        if (!entries)
          return nullptr;

        item->resolved_pool.reset(entries);
        item->pool_size = count;
      }
      return item->resolved_pool.get();
    }
    return nullptr;
  }

  void Machine::quickenOpcode(const uint8_t* site, uint8_t quick_op)
  {
    if (!site || *site == quick_op)
      return;

    auto* writable = const_cast<uint8_t*>(site);
    _quickened_sites.push_back({writable, *writable});
    *writable = quick_op;
  }

  const MethodInfo* Machine::getMethodInfo(const ClassFile& owner, std::string_view name, MethodCode code, uint16_t args, std::string_view result)
  {
    if (!code.bytes)
      return nullptr;

    const uintptr_t slot = (reinterpret_cast<uintptr_t>(code.bytes) >> 2) & (std::size(_method_info_cache) - 1);
    const uint16_t cached_index = _method_info_cache[slot];
    if (cached_index && _methods[cached_index - 1]->code == code.bytes)
      return _methods[cached_index - 1].get();

    for (size_t i = 0; i < _methods.size(); ++i)
      if (_methods[i]->code == code.bytes)
      {
        _method_info_cache[slot] = static_cast<uint16_t>(i + 1);
        return _methods[i].get();
      }

    // Гарантуємо, що карта меж уже побудована та кешована.
    const uint8_t* boundaries = nullptr;
    const uintptr_t boundary_slot = (reinterpret_cast<uintptr_t>(code.bytes) >> 2) & (std::size(_boundary_cache) - 1);
    const uint16_t b_idx = _boundary_cache[boundary_slot];
    if (b_idx && _boundary_entries[b_idx - 1].code == code.bytes)
    {
      boundaries = _boundary_entries[b_idx - 1].map.get();
    }
    else
    {
      for (size_t i = 0; i < _boundary_entries.size(); ++i)
        if (_boundary_entries[i].code == code.bytes)
        {
          _boundary_cache[boundary_slot] = static_cast<uint16_t>(i + 1);
          boundaries = _boundary_entries[i].map.get();
          break;
        }
    }
    if (!boundaries)
      return nullptr;

    auto info = std::make_unique<MethodInfo>();
    info->owner = &owner;
    info->resolved_pool = resolvedPool(&owner);
    info->code = code.bytes;
    info->boundaries = boundaries;
    info->name = name;
    info->result = result;
    info->method_code = code;
    info->args = args;
    info->is_clinit = name == "<clinit>";
    info->is_synchronized = (code.access & 0x20) != 0;
    info->is_static = (code.access & 8) != 0;

    const MethodInfo* ptr = info.get();
    _methods.push_back(std::move(info));
    if (_methods.size() <= UINT16_MAX)
      _method_info_cache[slot] = static_cast<uint16_t>(_methods.size());
    return ptr;
  }

  JME_IRAM_ATTR bool Machine::enterFast(const MethodInfo& method)
  {
    if (_depth == MAX_FRAMES || method.args > _top || method.args > method.method_code.max_locals) [[unlikely]]
      return false;

    const uint16_t base = _top - method.args;
    const uint32_t limit = base + method.method_code.max_locals + method.method_code.max_stack;
    if (limit > MAX_SLOTS) [[unlikely]]
      return false;

    Frame& frame = _frames[_depth];
    frame.owner = method.owner;
    frame.resolved_pool = method.resolved_pool;
    frame.name = method.name;
    frame.code = method.method_code;
    frame.boundaries = method.boundaries;
    frame.pc = 0;
    frame.base = base;
    frame.stack = base + method.method_code.max_locals;
    frame.limit = limit;
    frame.args = method.args;
    frame.result = method.result;
    frame.is_clinit = method.is_clinit;
    frame.monitor = {};
    frame.monitor_acquired = false;
    frame.image_pending = false;
    frame.media_pending = false;
    frame.stream_op = StreamOp::NONE;
    frame.object_pending = false;
    frame.object_ready = false;
    frame.append_pending = false;

    if (frame.stack > _top)
      std::fill(_slots.get() + _top, _slots.get() + frame.stack, Slot{});
    _top = frame.stack;
    ++_depth;
    return true;
  }

  static std::string_view takeType(std::string_view& descriptor)
  {
    if (descriptor.empty())
      return {};

    const size_t first = descriptor.find_first_not_of('[');
    if (first == descriptor.npos || first > 255)
      return {};

    size_t length = first + 1;
    if (descriptor[first] == 'L')
    {
      const size_t end = descriptor.find(';');
      if (end == descriptor.npos || end <= first + 1)
        return {};

      length = end + 1;
    }
    else
    {
      if (std::string_view("ZBCSIFJD").find(descriptor[first]) == descriptor.npos)
        return {};
    }

    const auto type = descriptor.substr(0, length);
    descriptor.remove_prefix(length);
    return type;
  }

  static bool wide(std::string_view type)
  {
    return type == "J" || type == "D";
  }

  static bool widePair(const Slot* value, char type)
  {
    return value[0].kind == (type == 'J' ? Kind::LONG_HIGH : Kind::DOUBLE_HIGH) &&
        value[1].kind == Kind::WIDE_LOW;
  }

  static uint32_t narrowInteger(uint32_t value, char type)
  {
    switch (type)
    {
      case 'Z':
        return value & 1u;
      case 'B':
        return static_cast<int8_t>(value);
      case 'C':
        return static_cast<uint16_t>(value);
      case 'S':
        return static_cast<int16_t>(value);
      default:
        return value;
    }
  }

  Slot Machine::loadString(const ClassFile& owner, uint16_t index)
  {
    const auto text = owner.stringLiteral(index);
    if (!text.data())
      return {};

    Slot ref = _heap.decodeString(text, true, true);
    if (ref.kind == Kind::EMPTY)
    {
      collect();
      ref = _heap.decodeString(text, true, true);
      if (ref.kind == Kind::EMPTY) [[unlikely]]
        log_e("JME: не вдалося декодувати або розмістити рядок #%u", index);
    }

    return ref;
  }

  bool Machine::initFields(LoadedClass& target)
  {
    const ClassFile& owner = *target.source;
    // Canvas зберігає слухача й команди після службових полів GameCanvas.
    target.instance_size = target.parent ? target.parent->instance_size :
                                           (owner.getParent() == GAME_CANVAS ? 5 : (owner.getParent() == CANVAS ? 3 : 0));
    const uint16_t count = owner.fieldCount();
    if (!count)
      return true;

    target.field_slots = count;
    for (uint16_t i = 0; i < count; ++i)
      target.field_slots += wide(owner.fieldAt(i).descriptor);

#if JME_DIAGNOSTICS_ENABLED
    target.fields.reset(static_cast<Slot*>(trackAllocation(_jar.allocationDiagnostics(), Diagnostics::AllocationKind::CLASS_FIELDS,
                                                           target.field_slots * sizeof(Slot), [&] { return ps_calloc(target.field_slots, sizeof(Slot)); })));
#else
    target.fields.reset(static_cast<Slot*>(ps_calloc(target.field_slots, sizeof(Slot))));
#endif
    if (!target.fields) [[unlikely]]
    {
      const auto name = owner.getName();
      log_e("JME: не вдалося виділити %u слотів полів класу %.*s", static_cast<unsigned>(target.field_slots),
            static_cast<int>(name.size()), name.data());
      return false;
    }

    uint32_t statics = target.field_slots;
    for (uint16_t i = 0; i < count; ++i)
    {
      const FieldInfo info = owner.fieldAt(i);
      if (info.descriptor.empty())
        return false;

      // Шаблон екземпляра росте від початку, статичні поля — від кінця.
      const uint32_t slots = wide(info.descriptor) ? 2 : 1;
      const uint32_t index = (info.access & 8) ? (statics -= slots) : target.own_fields;
      if (!(info.access & 8))
        target.own_fields += slots;

      Slot& value = target.fields[index];
      auto remaining = info.descriptor;
      const auto type = takeType(remaining);
      if (type.empty() || !remaining.empty())
        continue;

      if (slots == 2)
      {
        Slot& low = target.fields[index + 1];
        value.kind = type == "J" ? Kind::LONG_HIGH : Kind::DOUBLE_HIGH;
        low.kind = Kind::WIDE_LOW;
        if ((info.access & 8) && info.constant && owner.readWide(info.constant, value.bits, low.bits) != type.front())
          return false;

        continue;
      }

      value.kind = type.size() == 1 ? Kind::INT : Kind::NIL;
      if ((info.access & 8) && info.constant)
      {
        if (type == "Ljava/lang/String;")
        {
          value = loadString(owner, info.constant);
          if (value.kind != Kind::STRING)
            return false;

          continue;
        }

        if (value.kind != Kind::INT)
        {
          value.kind = Kind::EMPTY;
          continue;
        }

        if (!(type == "F" ? owner.readFloat(info.constant, value.bits) : owner.readInteger(info.constant, value.bits)))
          return false;

        value.bits = narrowInteger(value.bits, type.front());
      }
    }
    target.instance_size += target.own_fields;
    return true;
  }

  const LoadedClass* Machine::nativeBase(const LoadedClass* type) const
  {
    for (; type; type = type->parent)
      if (!type->source)
        return type;

    return nullptr;
  }

  LoadedClass* Machine::resolve(std::string_view name)
  {
    const uint32_t hash_slot = hashName(name) & (std::size(_class_hash) - 1);
    if (LoadedClass* cached = _class_hash[hash_slot]; cached && cached->name == name)
      return cached;

    if (name == OBJECT_CLASS)
    {
      for (const auto& existing : _classes)
        if (existing->name == OBJECT_CLASS)
        {
          _class_hash[hash_slot] = existing.get();
          return existing.get();
        }

      if (_classes.size() >= MAX_CLASSES) [[unlikely]]
      {
        log_e("JME: досягнуто ліміту класів (%u)", static_cast<unsigned>(MAX_CLASSES));
        return nullptr;
      }

      auto item = std::make_unique<LoadedClass>();
      item->name = OBJECT_CLASS;
      item->initialized = true;
      LoadedClass* ptr = item.get();
      _classes.push_back(std::move(item));
      _class_hash[hash_slot] = ptr;
      return ptr;
    }

    const size_t first = _classes.size();
    LoadedClass* parent = nullptr;
    while (name != OBJECT_CLASS && name != MIDLET && name != CANVAS && name != GAME_CANVAS)
    {
      if (name.empty() || name.front() == '[')
        return nullptr;

      for (size_t i = 0; i < _classes.size(); ++i)
      {
        if (_classes[i]->name != name)
          continue;

        if (i >= first)
          return nullptr;

        parent = _classes[i].get();
        break;
      }
      if (parent)
        break;
      if (_classes.size() >= MAX_CLASSES) [[unlikely]]
      {
        log_e("JME: досягнуто ліміту класів (%u)", static_cast<unsigned>(MAX_CLASSES));
        return nullptr;
      }

      auto item = std::make_unique<LoadedClass>();
      item->name = name;
      item->instance_size = nativeFields(name);
      if (item->instance_size)
      {
        if (!item->native_name.concat(name.data(), name.size()))
          return nullptr;
        item->name = {item->native_name.c_str(), item->native_name.length()};
        item->initialized = true;
        _classes.push_back(std::move(item));
        break;
      }

      if (name == _main.getName())
      {
        item->source = &_main;
      }
      else
      {
        item->file = std::make_unique<ClassFile>();
        if (!item->file->loadFrom(_jar, name)) [[unlikely]]
        {
          log_e("JME: не вдалося завантажити клас %.*s", static_cast<int>(name.size()), name.data());
          return nullptr;
        }

        item->source = item->file.get();
      }

      item->name = item->source->getName();
      name = item->source->getParent();
      _classes.push_back(std::move(item));
    }

    for (size_t i = _classes.size(); i > first; --i)
    {
      LoadedClass& type = *_classes[i - 1];
      type.parent = parent;
      if (type.source && !initFields(type))
        return nullptr;

      parent = &type;
    }
    if (parent)
      _class_hash[hash_slot] = parent;
    return parent;
  }

  Machine::InitResult Machine::initialize(LoadedClass& type)
  {
    while (!type.initialized && !(type.initializing && type.init_owner == _active))
    {
      LoadedClass* next = &type;
      while (next->parent && !next->parent->initialized &&
             !(next->parent->initializing && next->parent->init_owner == _active))
        next = next->parent;

      if (next->initialization_failed) [[unlikely]]
        return raiseException("java/lang/NoClassDefFoundError") ? InitResult::THROWN : InitResult::ERROR;

      if (next->initializing)
      {
        _yielded = true;
        return InitResult::PENDING;
      }

      const MethodCode code = next->source->findMethod("<clinit>", "()V");
      if (code.declared)
      {
        if (!(code.access & 8) || !enter(*next->source, "<clinit>", code, 0)) [[unlikely]]
          return InitResult::ERROR;

        next->initializing = true;
        next->init_owner = _active;
        return InitResult::PENDING;
      }
      next->initialized = true;
    }
    return InitResult::READY;
  }

  void Machine::failInitializers(uint16_t remaining_depth)
  {
    for (uint16_t i = _depth; i > remaining_depth; --i)
    {
      const Frame& frame = _frames[i - 1];
      if (frame.name != "<clinit>")
        continue;
      for (auto& type : _classes)
        if (type->source == frame.owner && type->initializing && type->init_owner == _active)
        {
          type->initializing = false;
          type->initialization_failed = true;
          type->init_owner = nullptr;
          break;
        }
    }
  }

  Slot Machine::createObject(const LoadedClass& type)
  {
    if (type.source ? !type.source->isConcrete() : (type.name == TIMER_TASK || type.name == FULL_CANVAS))
      return {};

    Slot ref = _heap.allocateSlots(&type, {}, type.instance_size);
    if (ref.kind == Kind::EMPTY)
    {
      collect();
      ref = _heap.allocateSlots(&type, {}, type.instance_size);
      if (ref.kind == Kind::EMPTY) [[unlikely]]
      {
        log_e("JME: не вдалося створити об'єкт %.*s, полів: %u", static_cast<int>(type.name.size()),
              type.name.data(), type.instance_size);
        _heap.logAllocationFailure(type.instance_size, sizeof(Slot));
        return {};
      }
    }

    for (const LoadedClass* item = &type; item; item = item->parent)
      if (item->own_fields)
        std::copy_n(item->fields.get(), item->own_fields, _heap.field(ref, item->instance_size - item->own_fields));

    return ref;
  }

  bool Machine::instanceOf(Slot value, std::string_view name) const
  {
    if (name.empty())
      return false;
    if (name == OBJECT_CLASS)
      return value.kind > Kind::NIL;
    if (name.front() == '[')
      return value.kind == Kind::ARRAY && accepts(value, name);

    switch (value.kind)
    {
      case Kind::OBJECT:
        return derives(_heap.classOf(value), name);
      case Kind::STRING:
        return name == STRING_CLASS;
      case Kind::CLASS:
        return name == "java/lang/Class";
      case Kind::FONT:
        return name == FONT;
      case Kind::IMAGE:
        return name == IMAGE_CLASS;
      case Kind::DEVICE:
        return value.bits == 0 ? name == DISPLAY_CLASS : (name == PRINT_STREAM || name == OUTPUT_STREAM);
      case Kind::PEN:
        return name == GRAPHICS || name == DIRECT_GRAPHICS;
      default:
        return false;
    }
  }

  bool Machine::accepts(Slot value, std::string_view type) const
  {
    if (type.empty())
      return false;
    if (type.size() == 1)
      return !wide(type) && value.kind == Kind::INT;
    if (value.kind == Kind::NIL)
      return true;
    if (type.front() != '[')
      return instanceOf(value, type.substr(1, type.size() - 2));
    if (type.size() == 2)
      return _heap.elementType(value) == type[1] && type[1] != 'L';

    const auto component = _heap.component(value);
    if (type[1] == '[')
      return component == type.substr(1);

    return !component.empty() && type[1] == 'L' && type.back() == ';' &&
        (component == type.substr(2, type.size() - 3) || type == "[Ljava/lang/Object;");
  }

  bool Machine::accessField(const Frame& frame, uint8_t opcode, MemberRef field, uint16_t index)
  {
    const bool store = opcode == 0xb3 || opcode == 0xb5;
    const bool instance = opcode >= 0xb4;
    const uint16_t width = wide(field.descriptor) ? 2 : 1;
    const uint16_t consumed = (store ? width : 0) + instance;
    if (_top - frame.stack < consumed || (!store && _top - consumed + width > frame.limit)) [[unlikely]]
      return false;

    const uint16_t base = _top - consumed;
    const uintptr_t field_hash = (reinterpret_cast<uintptr_t>(frame.owner) >> 3) ^ index;
    FieldCache& cached = _field_cache[field_hash & (std::size(_field_cache) - 1)];
    const LoadedClass* receiver = instance && _slots[base].kind == Kind::OBJECT ? _heap.classOf(_slots[base]) : nullptr;
    const bool known_receiver = receiver && cached.owner == frame.owner && cached.index == index && cached.receiver == receiver;
    if (instance && !known_receiver && !instanceOf(_slots[base], field.owner)) [[unlikely]]
    {
      if (_slots[base].kind == Kind::NIL)
        return raiseException(NULL_POINTER);

      log_e("JME: несумісний об'єкт для доступу до поля: kind=%u", static_cast<unsigned>(_slots[base].kind));
      return false;
    }

    if (cached.owner != frame.owner || cached.index != index)
    {
      cached.owner = nullptr;
      for (LoadedClass* type = resolve(field.owner); type && type->source; type = type->parent)
      {
        const ClassFile& owner = *type->source;
        uint32_t statics = type->field_slots;
        uint32_t offset = type->instance_size - type->own_fields;
        for (uint16_t i = 0; i < owner.fieldCount(); ++i)
        {
          const FieldInfo info = owner.fieldAt(i);
          const bool is_static = info.access & 8;
          const uint32_t slots = wide(info.descriptor) ? 2 : 1;
          const uint32_t position = is_static ? (statics -= slots) : offset;
          if (!is_static)
            offset += slots;

          if (info.name != field.name || info.descriptor != field.descriptor)
            continue;

          cached = {frame.owner, type, nullptr, position, index, info.access, static_cast<uint8_t>(width), false};
          break;
        }
        if (cached.owner)
          break;
      }
    }
    if (!cached.owner || static_cast<bool>(cached.access & 8) == instance) [[unlikely]]
    {
      log_e("JME: поле не знайдене або його static-ознака не відповідає інструкції");
      return false;
    }
    if (receiver && !known_receiver)
      cached.receiver = receiver;

    Slot* value = instance ? _heap.field(_slots[base], cached.offset) : &cached.type->fields[cached.offset];
    if (!value || value->kind == Kind::EMPTY) [[unlikely]]
    {
      log_e("JME: значення поля недоступне або його тип не підтримується");
      return false;
    }

    if (store)
    {
      if ((cached.access & 0x10) && (frame.owner != cached.type->source || frame.name != (instance ? "<init>" : "<clinit>"))) [[unlikely]]
        return false;

      const Slot* incoming = _slots.get() + _top - width;
      if (width == 2 ? !widePair(incoming, field.descriptor.front()) : !accepts(*incoming, field.descriptor)) [[unlikely]]
        return false;

      std::copy_n(incoming, width, value);
      if (value->kind == Kind::INT)
        value->bits = narrowInteger(value->bits, field.descriptor.front());
      _top = base;
    }
    else
    {
      std::copy_n(value, width, _slots.get() + base);
      _top = base + width;
    }
    return true;
  }

  void Machine::collect()
  {
#if JME_DIAGNOSTICS_ENABLED
    const uint32_t diag_gc_started = diagnosticMicros();
#endif
    _heap.mark(_slots.get(), _top);
    for (uint16_t i = 0; i < _depth; ++i)
    {
      _heap.mark(&_frames[i].image_stream, 1);
      _heap.mark(&_frames[i].image_buffer, 1);
      _heap.mark(&_frames[i].media_mime, 1);
      _heap.mark(&_frames[i].stream_object, 1);
      _heap.mark(&_frames[i].stream_buffer, 1);
      _heap.mark(&_frames[i].object_string, 1);
    }
    for (const auto& worker : _workers)
    {
      _heap.mark(&worker->owner, 1);
      _heap.mark(&worker->receiver, 1);
      _heap.mark(&worker->thread, 1);
      _heap.mark(&worker->wait.object, 1);
      _heap.mark(worker->slots.get(), worker->top);
      for (uint16_t i = 0; i < worker->depth; ++i)
      {
        _heap.mark(&worker->frames[i].image_stream, 1);
        _heap.mark(&worker->frames[i].image_buffer, 1);
        _heap.mark(&worker->frames[i].media_mime, 1);
        _heap.mark(&worker->frames[i].stream_object, 1);
        _heap.mark(&worker->frames[i].stream_buffer, 1);
        _heap.mark(&worker->frames[i].object_string, 1);
      }
    }
    _heap.mark(&_app, 1);
    _heap.mark(&_current, 1);
    _heap.mark(&_graphics3d, 1);
    for (const auto& light : _m3g_lights)
    {
      _heap.mark(&light.light, 1);
      _heap.mark(&light.transform, 1);
    }
    _heap.mark(&_runtime, 1);
    _heap.mark(&_main_thread, 1);
    _heap.mark(&_main_wait.object, 1);
    for (const auto& monitor : _monitors)
      _heap.mark(&monitor.object, 1);
    _heap.mark(_open_stores.data(), _open_stores.size());
    _heap.mark(&_player, 1);
    _heap.mark(&_effect_player, 1);
    _heap.mark(&_bluetooth_listener, 1);
    _heap.mark(&_bluetooth_local, 1);
    _heap.mark(&_bluetooth_service_listener, 1);
    for (const auto& event : _media_events)
    {
      _heap.mark(&event.player, 1);
      _heap.mark(&event.listener, 1);
    }
    for (const auto& call : _serial_calls)
      _heap.mark(&call.runnable, 1);
    for (const auto& type : _classes)
      if (type->fields)
        _heap.mark(type->fields.get(), type->field_slots);
    _heap.sweep();
#if JME_DIAGNOSTICS_ENABLED
    _diagnostics.gc_us += static_cast<uint32_t>(diagnosticMicros()) - diag_gc_started;
    ++_diagnostics.gc_count;
#endif
  }

  Slot Machine::allocate(uint32_t length, uint8_t type)
  {
    Slot ref = type ? _heap.allocate(type, length) : _heap.allocateString(length);
    if (ref.kind == Kind::EMPTY)
    {
      collect();
      ref = type ? _heap.allocate(type, length) : _heap.allocateString(length);
      if (ref.kind == Kind::EMPTY) [[unlikely]]
      {
        const uint8_t stride = type == 0 || type == 5 || type == 9 ? 2 :
            type == 4 || type == 8                                 ? 1 :
            type == 10                                             ? 4 :
            type == 7 || type == 11                                ? 8 :
                                                                     0;
        log_e("JME: не вдалося виділити %s: тип=%u, довжина=%u",
              type ? "масив" : "рядок", static_cast<unsigned>(type), length);
        if (stride)
          _heap.logAllocationFailure(length, stride);
        else
          log_e("JME: непідтримуваний тип масиву: %u", static_cast<unsigned>(type));
      }
    }
    return ref;
  }

  bool Machine::arrayOp(uint16_t available, uint8_t opcode, uint8_t type)
  {
    if (opcode == 0xbc)
    {
      if (!available || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      const uint32_t length = _slots[_top - 1].bits;
      if (length > INT32_MAX)
        return raiseException("java/lang/NegativeArraySizeException");

      uint8_t stride = 0;
      switch (type)
      {
        case 4:
        case 8:
          stride = 1;
          break;
        case 5:
        case 9:
          stride = 2;
          break;
        case 6:
        case 10:
          stride = 4;
          break;
        case 7:
        case 11:
          stride = 8;
          break;
        default:
          log_e("JME: непідтримуваний тип newarray: %u", static_cast<unsigned>(type));
          return false;
      }
      const Slot ref = allocate(length, type);
      if (ref.kind != Kind::ARRAY) [[unlikely]]
      {
        log_e("JME: не вдалося створити масив: тип=%u, довжина=%u, байт на елемент=%u",
              static_cast<unsigned>(type), length, static_cast<unsigned>(stride));
        return raiseException("java/lang/OutOfMemoryError");
      }

      _slots[_top - 1] = ref;
      return true;
    }

    const bool pair = opcode == 0x2f || opcode == 0x31 || opcode == 0x50 || opcode == 0x52;
    const uint16_t count = opcode == 0xbe ? 1 : (opcode >= 0x4f ? 3 + pair : 2);
    if (available < count) [[unlikely]]
      return false;

    Slot* args = _slots.get() + _top - count;
    if (args[0].kind == Kind::NIL) [[unlikely]]
    {
      if (raiseException(NULL_POINTER))
        return true;

      log_e("JME: null-масив: NullPointerException не перехоплено або не створено");
      return false;
    }

    if (opcode == 0x53 && args[2].kind != Kind::NIL && !instanceOf(args[2], _heap.component(args[0]))) [[unlikely]]
    {
      if (raiseException("java/lang/ArrayStoreException"))
        return true;

      log_e("JME: несумісний тип елемента масиву");
      return false;
    }

    if (!_heap.access(opcode, args, count)) [[unlikely]]
    {
      if (opcode == 0xbe)
        log_e("JME: arraylength отримав некоректне посилання, kind=%u", static_cast<unsigned>(args[0].kind));
      else
      {
        Slot array_length = args[0];
        if (count >= 2 && args[1].kind == Kind::INT && _heap.access(0xbe, &array_length, 1) &&
            args[1].bits >= array_length.bits)
        {
          if (raiseException("java/lang/ArrayIndexOutOfBoundsException"))
            return true;

          log_e("JME: індекс масиву %d поза межами довжини %u", static_cast<int32_t>(args[1].bits), array_length.bits);
        }
        else
        {
          log_e("JME: некоректна операція з масивом: opcode=0x%02x, тип=%c, аргументів=%u",
                static_cast<unsigned>(opcode), _heap.elementType(args[0]) ? _heap.elementType(args[0]) : '?',
                static_cast<unsigned>(count));
        }
      }
      return false;
    }

    _top -= count >= 3 ? count : count - 1 - pair;
    return true;
  }

  Slot* Machine::allocateStack()
  {
    const size_t stack_bytes = MAX_SLOTS * sizeof(Slot);
    const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    Slot* slots = nullptr;
    if (heap_caps_get_free_size(caps) > INTERNAL_RAM_RESERVE + stack_bytes)
#if JME_DIAGNOSTICS_ENABLED
      slots = static_cast<Slot*>(trackAllocation(_jar.allocationDiagnostics(), Diagnostics::AllocationKind::STACK, stack_bytes,
                                                 [=] { return heap_caps_malloc(stack_bytes, caps); }));
#else
      slots = static_cast<Slot*>(heap_caps_malloc(stack_bytes, caps));
#endif
#if JME_DIAGNOSTICS_ENABLED
    const bool internal = slots != nullptr;
#endif
    if (!slots)
#if JME_DIAGNOSTICS_ENABLED
      slots = static_cast<Slot*>(trackAllocation(_jar.allocationDiagnostics(), Diagnostics::AllocationKind::STACK, stack_bytes,
                                                 [=] { return ps_malloc(stack_bytes); }));
#else
      slots = static_cast<Slot*>(ps_malloc(stack_bytes));
#endif

#if JME_DIAGNOSTICS_ENABLED
    if (slots)
    {
#ifdef ARDUINO
      log_i("JME diagnostics: Java stack allocated in %s (%u bytes)", internal ? "internal RAM" : "PSRAM",
            static_cast<unsigned>(stack_bytes));
#else
      log_i("JME diagnostics: Java stack allocated in PC heap (%u bytes; %s allocation path)",
            static_cast<unsigned>(stack_bytes), internal ? "internal" : "PSRAM");
#endif
    }
#endif
    return slots;
  }

  bool Machine::start(uint16_t width, uint16_t height, uint8_t volume, uint16_t frame_delay_ms, bool windows_1251)
  {
    if (_frames || !width || !height || width > UI_WIDTH || height > UI_HEIGHT || volume > 100) [[unlikely]]
    {
      log_e("JME: некоректні параметри запуску або VM вже запущена: екран=%ux%u, межа=%ux%u, гучність=%u%%",
            static_cast<unsigned>(width), static_cast<unsigned>(height), static_cast<unsigned>(UI_WIDTH),
            static_cast<unsigned>(UI_HEIGHT), static_cast<unsigned>(volume));
      return false;
    }

#if JME_DIAGNOSTICS_ENABLED
    _diagnostics.period_ms = millis();
#endif
    _entry = resolve(_main.getName());
    if (!_entry || !_main.isConcrete() || !derives(_entry, MIDLET)) [[unlikely]]
    {
      log_e("JME: не вдалося зв'язати стартовий клас MIDlet");
      return false;
    }

    _slots.reset(allocateStack());

    if (!_slots) [[unlikely]]
    {
      log_e("JME: не вдалося виділити стек головного потоку: %u байт", static_cast<unsigned>(MAX_SLOTS * sizeof(Slot)));
      return false;
    }

    _frames.reset(new Frame[MAX_FRAMES]);
    _width = width;
    _height = height;
    _volume = volume;
    _frame_delay_ms = frame_delay_ms;
    _windows_1251 = windows_1251;
    _encoding_warning = false;
    _pace_until = 0;
    _status = Status::RUNNING;
    _display.fillScreen(0);
    log_i("JME: VM initialized, screen=%ux%u volume=%u%% delay=%u ms encoding=%s", static_cast<unsigned>(_width),
          static_cast<unsigned>(_height), static_cast<unsigned>(_volume), static_cast<unsigned>(_frame_delay_ms),
          _windows_1251 ? "windows-1251" : "UTF-8");
    return true;
  }

  bool Machine::enter(const ClassFile& owner, std::string_view name, MethodCode code, uint16_t args, std::string_view result)
  {
    if (!code.bytes || _depth == MAX_FRAMES || args > _top || args > code.max_locals) [[unlikely]]
    {
      const auto type = owner.getName();
      log_e("JME: не вдалося викликати %.*s.%.*s: код=%s, глибина=%u/%u, аргументи=%u, слоти=%u, локальні=%u",
            static_cast<int>(type.size()), type.data(), static_cast<int>(name.size()), name.data(),
            code.bytes ? "є" : "відсутній", static_cast<unsigned>(_depth), static_cast<unsigned>(MAX_FRAMES),
            static_cast<unsigned>(args), static_cast<unsigned>(_top), static_cast<unsigned>(code.max_locals));
      return false;
    }

    const uint16_t base = _top - args;
    const uint32_t limit = base + code.max_locals + code.max_stack;
    if (limit > MAX_SLOTS) [[unlikely]]
    {
      log_e("JME: для виклику %.*s потрібно %u слотів стека, ліміт=%u", static_cast<int>(name.size()), name.data(),
            static_cast<unsigned>(limit), static_cast<unsigned>(MAX_SLOTS));
      return false;
    }

    Slot monitor{};
    if (code.access & 0x20)
    {
      if (code.access & 8)
      {
        uint32_t index = 0;
        while (index < _classes.size() && _classes[index]->source != &owner)
          ++index;
        if (index == _classes.size()) [[unlikely]]
          return false;

        monitor = {index, Kind::CLASS};
      }
      else
      {
        if (!args || _slots[base].kind <= Kind::NIL) [[unlikely]]
          return false;

        monitor = _slots[base];
      }
    }

    Frame& frame = _frames[_depth];
    const uint8_t* boundaries = nullptr;
    const uintptr_t boundary_slot = (reinterpret_cast<uintptr_t>(code.bytes) >> 2) & (std::size(_boundary_cache) - 1);
    const uint16_t cached_index = _boundary_cache[boundary_slot];
    if (cached_index && _boundary_entries[cached_index - 1].code == code.bytes)
    {
      boundaries = _boundary_entries[cached_index - 1].map.get();
#if JME_DIAGNOSTICS_ENABLED
      ++_diagnostics.boundary_cache_hits;
#endif
    }
    else
    {
      for (size_t i = 0; i < _boundary_entries.size(); ++i)
        if (_boundary_entries[i].code == code.bytes)
        {
          _boundary_cache[boundary_slot] = static_cast<uint16_t>(i + 1);
          boundaries = _boundary_entries[i].map.get();
#if JME_DIAGNOSTICS_ENABLED
          ++_diagnostics.boundary_cache_hits;
#endif
          break;
        }
    }

    if (!boundaries)
    {
      const uint16_t size = (code.size + 7) / 8;
      uint8_t* buffer = nullptr;
      std::unique_ptr<uint8_t[], ReleaseBuffer> owned;
      if (_boundary_entries.size() < 1024)
      {
#if JME_DIAGNOSTICS_ENABLED
        const uint32_t allocation_started = diagnosticMicros();
        owned.reset(static_cast<uint8_t*>(trackAllocation(_jar.allocationDiagnostics(), Diagnostics::AllocationKind::INSTRUCTION_MAP,
                                                          size, [=] { return ps_malloc(size); })));
        _diagnostics.boundary_alloc_us += diagnosticMicros() - allocation_started;
        ++_diagnostics.boundary_allocations;
        _diagnostics.boundary_alloc_bytes += size;
#else
        owned.reset(static_cast<uint8_t*>(ps_malloc(size)));
#endif
        if (!owned) [[unlikely]]
        {
#if JME_DIAGNOSTICS_ENABLED
          ++_diagnostics.boundary_alloc_failed;
#endif
          log_e("JME: не вдалося виділити %u байт для перевірки меж інструкцій методу %.*s",
                static_cast<unsigned>(size), static_cast<int>(name.size()), name.data());
          return false;
        }

        buffer = owned.get();
      }
      else
      {
        if (size > frame.fallback_capacity)
        {
#if JME_DIAGNOSTICS_ENABLED
          const uint32_t allocation_started = diagnosticMicros();
          frame.fallback_boundaries.reset(static_cast<uint8_t*>(trackAllocation(_jar.allocationDiagnostics(), Diagnostics::AllocationKind::INSTRUCTION_MAP,
                                                                                size, [=] { return ps_malloc(size); })));
          _diagnostics.boundary_alloc_us += diagnosticMicros() - allocation_started;
          ++_diagnostics.boundary_allocations;
          _diagnostics.boundary_alloc_bytes += size;
#else
          frame.fallback_boundaries.reset(static_cast<uint8_t*>(ps_malloc(size)));
#endif
          if (!frame.fallback_boundaries) [[unlikely]]
          {
#if JME_DIAGNOSTICS_ENABLED
            ++_diagnostics.boundary_alloc_failed;
#endif
            log_e("JME: не вдалося виділити %u байт для перевірки меж інструкцій методу %.*s",
                  static_cast<unsigned>(size), static_cast<int>(name.size()), name.data());
            return false;
          }

          frame.fallback_capacity = size;
        }
        buffer = frame.fallback_boundaries.get();
      }

#if JME_DIAGNOSTICS_ENABLED
      const uint32_t build_started = diagnosticMicros();
#endif
      memset(buffer, 0, size);
      for (uint32_t pc = 0; pc < code.size;)
      {
        const uint8_t op = code.bytes[pc];
        const uint32_t length = op == 0xaa || op == 0xab ? switchSize(code, pc) :
            op == 0xc4                                   ? wideSize(code, pc) :
                                                           instructionSize(op);
        if (!length || length > code.size - pc) [[unlikely]]
        {
          const auto type = owner.getName();
          log_e("JME: %.*s.%.*s pc=%u opcode=0x%02x", static_cast<int>(type.size()), type.data(),
                static_cast<int>(name.size()), name.data(), pc, code.bytes[pc]);
          return false;
        }

        buffer[pc / 8] |= 1u << (pc % 8);
        pc += length;
      }
      // Перевіряємо цілі статичних переходів один раз, щоб не читати карту меж із PSRAM на кожному циклі.
      for (uint32_t pc = 0; pc < code.size;)
      {
        const uint8_t op = code.bytes[pc];
        const uint32_t length = op == 0xaa || op == 0xab ? switchSize(code, pc) :
            op == 0xc4                                   ? wideSize(code, pc) :
                                                           instructionSize(op);
        if ((op >= 0x99 && op <= 0xa7) || op == 0xc6 || op == 0xc7)
        {
          const int32_t target = static_cast<int32_t>(pc) + static_cast<int16_t>((code.bytes[pc + 1] << 8) | code.bytes[pc + 2]);
          if (target < 0 || static_cast<uint32_t>(target) >= code.size ||
              !(buffer[target / 8] & (1u << (target % 8)))) [[unlikely]]
          {
            const auto type = owner.getName();
            log_e("JME: %.*s.%.*s pc=%u хибна ціль переходу=%d", static_cast<int>(type.size()), type.data(),
                  static_cast<int>(name.size()), name.data(), pc, target);
            return false;
          }
        }
        pc += length;
      }
#if JME_DIAGNOSTICS_ENABLED
      ++_diagnostics.boundary_builds;
      _diagnostics.boundary_build_us += diagnosticMicros() - build_started;
#endif
      if (owned)
      {
        _boundary_entries.push_back({code.bytes, std::move(owned)});
        _boundary_cache[boundary_slot] = static_cast<uint16_t>(_boundary_entries.size());
      }
      boundaries = buffer;
    }

    frame.owner = &owner;
    frame.resolved_pool = resolvedPool(&owner);
    frame.name = name;
    frame.code = code;
    frame.boundaries = boundaries;
    frame.pc = 0;
    frame.base = base;
    frame.stack = base + code.max_locals;
    frame.limit = limit;
    frame.args = args;
    frame.result = result;
    frame.is_clinit = name == "<clinit>";
    frame.monitor = monitor;
    frame.monitor_acquired = false;
    frame.image_stream = {};
    frame.image_buffer = {};
    frame.media_mime = {};
    frame.image_size = 0;
    frame.image_chunk = 8;
    frame.image_pending = false;
    frame.image_waiting = false;
    frame.media_pending = false;
    frame.stream_object = {};
    frame.stream_buffer = {};
    frame.stream_op = StreamOp::NONE;
    frame.stream_waiting = false;
    frame.object_string = {};
    frame.object_pending = false;
    frame.object_ready = false;
    frame.append_pending = false;
    std::fill(_slots.get() + _top, _slots.get() + frame.stack, Slot{});
    _top = frame.stack;
    ++_depth;
    return true;
  }

  void Machine::setKeys(uint16_t keys, uint16_t repeat)
  {
    if (_current.kind != Kind::OBJECT || _stage == Stage::STOP)
      return;

    keys &= (1u << std::size(KEY_CODES)) - 1;
    const uint16_t pressed = keys & ~_held;
#if JME_DIAGNOSTICS_ENABLED
    const uint16_t queued = pressed & ~_pressed;
    if (queued)
      _diagnostics.queueKeys(queued, millis());
#endif
    _latched |= pressed;
    _pressed |= pressed;
    _held = keys;
    _repeat = (_repeat | repeat) & _held & _delivered & ~_pressed;
    if (_status == Status::IDLE && (_pressed || _repeat || _held != _delivered))
      _status = Status::RUNNING;
  }

  void Machine::setPointer(bool down, uint16_t x, uint16_t y)
  {
    const bool pressed = down && !_touch_down;
    _touch_down = down;
    if (_current.kind != Kind::OBJECT || _stage == Stage::STOP)
      return;
    if (!pressed && !_captured)
      return;

    const int32_t local_x = static_cast<int32_t>(x) - (UI_WIDTH - _width) / 2;
    const int32_t local_y = static_cast<int32_t>(y) - (UI_HEIGHT - _height) / 2;
    const uint16_t height = canvasHeight(_current);
    if (pressed)
    {
      // Залишаємо місце для відпускання навіть під час тривалого paint().
      _captured = local_x >= 0 && local_y >= 0 && local_x < _width && local_y < height &&
          _event_count < std::size(_events) - 1;
    }
    if (!_captured)
      return;

    if (down)
    {
      x = std::clamp<int32_t>(local_x, 0, _width - 1);
      y = std::clamp<int32_t>(local_y, 0, height - 1);
      if (!pressed && x == _touch_x && y == _touch_y)
        return;

      _touch_x = x;
      _touch_y = y;
      if (_event_count && _events[_event_count - 1].action == PointerAction::DRAG)
        --_event_count;
      if (_event_count == std::size(_events) - 1)
        return;
    }
    else
    {
      _captured = false;
    }

    const auto action = pressed ? PointerAction::PRESS : (down ? PointerAction::DRAG : PointerAction::RELEASE);
    _events[_event_count++] = {_touch_x, _touch_y, action};
    if (_status == Status::IDLE)
      _status = Status::RUNNING;
  }

  bool Machine::dispatchPointer()
  {
    const PointerEvent event = _events[0];
    --_event_count;
    std::move(_events + 1, _events + 1 + _event_count, _events);
    const char* name = event.action == PointerAction::PRESS ? "pointerPressed" :
        event.action == PointerAction::DRAG                 ? "pointerDragged" :
                                                              "pointerReleased";
    MethodCode code;
    const ClassFile* owner = lookup(_heap.classOf(_current), name, "(II)V", code);
    if (!owner)
      return true;

    _slots[_top++] = _current;
    _slots[_top++] = {event.x, Kind::INT};
    _slots[_top++] = {event.y, Kind::INT};
    return !(code.access & 8) && enter(*owner, name, code, 3);
  }

  Slot Machine::selectCommand(Slot list, bool right)
  {
    uint32_t capacity = 0;
    const Slot* commands = _heap.references(list, capacity);
    Slot selected{};
    int32_t priority = INT32_MAX;
    for (uint32_t i = 0; i < capacity; ++i)
    {
      const Slot* command = _heap.field(commands[i], 0);
      if (!command)
        continue;

      const uint32_t type = command[1].bits;
      // BACK, CANCEL, STOP та EXIT належать правій програмній клавіші.
      const bool negative = type == 2 || type == 3 || type == 6 || type == 7;
      const int32_t rank = command[2].bits;
      if (negative == right && (selected.kind == Kind::EMPTY || rank < priority))
      {
        selected = commands[i];
        priority = rank;
      }
    }
    return selected;
  }

  uint16_t Machine::canvasHeight(Slot canvas)
  {
    if (instanceOf(canvas, FULL_CANVAS))
      return _height;
    const bool game = instanceOf(canvas, GAME_CANVAS);
    const Slot* fields = _heap.field(canvas, game ? 2 : 0);
    if (!fields || fields[2].bits || _height <= COMMAND_HEIGHT || (game && fields[1].kind != Kind::ARRAY))
      return _height;

    return _height - COMMAND_HEIGHT;
  }

  bool Machine::dispatchKey()
  {
    const uint16_t released = _delivered & (~_held | _pressed);
    const uint16_t pending = released ? released : (_pressed ? _pressed : _repeat);
    const uint16_t bit = pending & -pending;
    const bool pressed = !released && _pressed;
    const char* name;
    if (released)
    {
      name = "keyReleased";
      _delivered &= ~bit;
    }
    else if (_pressed)
    {
      name = "keyPressed";
      _pressed &= ~bit;
      _delivered |= bit;
    }
    else
    {
      name = "keyRepeated";
      _repeat &= ~bit;
    }

    const uint32_t index = __builtin_ctz(bit);
#if JME_DIAGNOSTICS_ENABLED
    if (pressed)
      _diagnostics.deliverKey(index, KEY_CODES[index], millis(), _paint_depth != 0, _workers.size());
#endif
    if (_command_keys & bit)
    {
      if (released)
        _command_keys &= ~bit;

      return true;
    }
    if (index >= 12 && pressed)
    {
      const Slot* fields = _heap.field(_current, instanceOf(_current, GAME_CANVAS) ? 2 : 0);
      if (fields && fields[0].kind == Kind::OBJECT)
      {
        const Slot selected = selectCommand(fields[1], index == 13);
        if (selected.kind == Kind::OBJECT)
        {
          MethodCode code;
          const ClassFile* owner = lookup(_heap.classOf(fields[0]), "commandAction", COMMAND_ACTION, code);
          if (!owner || (code.access & 8))
            return false;

          _command_keys |= bit;
          _slots[_top++] = fields[0];
          _slots[_top++] = selected;
          _slots[_top++] = _current;
          return enter(*owner, "commandAction", code, 3);
        }
      }
    }

    if (index < std::size(GAME_ACTIONS) && GAME_ACTIONS[index] && instanceOf(_current, GAME_CANVAS))
    {
      const Slot* suppress = _heap.field(_current, 0);
      if (suppress && suppress->bits)
        return true;
    }

    MethodCode code;
    const ClassFile* owner = lookup(_heap.classOf(_current), name, "(I)V", code);
    if (!owner)
      return true;

    const int32_t key = KEY_CODES[index];
    _slots[_top++] = _current;
    _slots[_top++] = {static_cast<uint32_t>(key), Kind::INT};
    return !(code.access & 8) && enter(*owner, name, code, 2);
  }

  bool Machine::dispatchMedia()
  {
    const MediaEvent event = _media_events.front();
    MethodCode code;
    const ClassFile* owner = lookup(_heap.classOf(event.listener), "playerUpdate", PLAYER_UPDATE, code);
    if (!owner || (code.access & 8))
      return false;

    const Slot name = decode(event.name);
    if (name.kind != Kind::STRING)
      return false;

    _media_events.erase(_media_events.begin());
    _slots[_top++] = event.listener;
    _slots[_top++] = event.player;
    _slots[_top++] = name;
    _slots[_top++] = {0, Kind::NIL};
    return enter(*owner, "playerUpdate", code, 4);
  }

  bool Machine::dispatchBluetoothInquiry()
  {
    MethodCode code;
    const ClassFile* owner = lookup(_heap.classOf(_bluetooth_listener), "inquiryCompleted", "(I)V", code);
    if (!owner || (code.access & 8) || _top > MAX_SLOTS - 2) [[unlikely]]
    {
      log_e("JME: не вдалося викликати DiscoveryListener.inquiryCompleted");
      return false;
    }

    _slots[_top++] = _bluetooth_listener;
    _slots[_top++] = {_bluetooth_inquiry_result, Kind::INT};
    _bluetooth_listener = {};
    _bluetooth_inquiry_ready = false;
    return enter(*owner, "inquiryCompleted", code, 2);
  }

  bool Machine::dispatchBluetoothService()
  {
    MethodCode code;
    const ClassFile* owner = lookup(_heap.classOf(_bluetooth_service_listener), "serviceSearchCompleted", "(II)V", code);
    if (!owner || (code.access & 8) || _top > MAX_SLOTS - 3) [[unlikely]]
    {
      log_e("JME: не вдалося викликати DiscoveryListener.serviceSearchCompleted");
      return false;
    }
    _slots[_top++] = _bluetooth_service_listener;
    _slots[_top++] = {_bluetooth_service_id, Kind::INT};
    _slots[_top++] = {_bluetooth_service_result, Kind::INT};
    _bluetooth_service_listener = {};
    _bluetooth_service_phase = 0;
    return enter(*owner, "serviceSearchCompleted", code, 3);
  }

  bool Machine::scheduleBluetoothInquiry()
  {
    bool inquiry = _bluetooth_inquiry_ready;
    bool service = _bluetooth_service_phase != 0;
    for (const auto& worker : _workers)
      if (worker->bluetooth_callback && !worker->cancelled)
      {
        if (worker->inquiry_callback)
          inquiry = false;
        else
          service = false;
      }

    if (!inquiry && !service)
      return true;

    if (_active)
      swapStack(*_active);

    auto worker = std::make_unique<Worker>();
    worker->frames.reset(new Frame[MAX_FRAMES]);
    worker->slots.reset(allocateStack());
    if (!worker->slots) [[unlikely]]
    {
      log_e("JME: недостатньо пам'яті для потоку Bluetooth-подій");
      return false;
    }
    worker->bluetooth_callback = true;
    worker->inquiry_callback = inquiry;
    Worker* callback = worker.get();
    _workers.push_back(std::move(worker));
    swapStack(*callback);
    const bool result = inquiry ? dispatchBluetoothInquiry() : dispatchBluetoothService();
    swapStack(*callback);
    if (!result)
      callback->cancelled = true;
    return result;
  }

  bool Machine::advance()
  {
    if (_stage == Stage::STOP)
    {
      _status = Status::FINISHED;
      return true;
    }

    if (_stage == Stage::INIT_CLASS)
    {
      const InitResult init = initialize(*_entry);
      if (init == InitResult::ERROR)
        return false;
      if (init != InitResult::READY || _depth)
        return true;

      _app = createObject(*_entry);
      if (_app.kind == Kind::EMPTY)
        return false;

      _stage = Stage::CONSTRUCT;
    }

    if (_stage == Stage::CONSTRUCT || _stage == Stage::START)
    {
      const bool construct = _stage == Stage::CONSTRUCT;
      const char* name = construct ? "<init>" : "startApp";
      MethodCode code;
      const ClassFile* owner = lookup(_entry, name, "()V", code);
      _stage = construct ? Stage::START : Stage::PAINT;
      _slots[_top++] = _app;
      return owner && !(code.access & 8) && enter(*owner, name, code, 1);
    }

    const bool input_pending = _current.kind == Kind::OBJECT &&
        (_pressed || _repeat || _held != _delivered || _event_count);
    if (_stage == Stage::PAINT && !_serial_calls.empty() && !_paint_depth &&
        (!_serial_dispatched || (_media_events.empty() && !input_pending)))
    {
      if (_serial_calls.front().repaint_pending && _current.kind == Kind::OBJECT && !_dirty.empty())
        return paint();

      Slot runnable = _serial_calls.front().runnable;
      MethodCode code;
      const ClassFile* owner = lookup(_heap.classOf(runnable), "run", "()V", code);
      uint16_t wrappers = 0;
      while (!owner && instanceOf(runnable, THREAD))
      {
        if (++wrappers > MAX_FRAMES) [[unlikely]]
          return false;
        const Slot* thread = _heap.field(runnable, 0);
        if (!thread) [[unlikely]]
          return false;
        runnable = thread[1];
        if (runnable.kind == Kind::NIL)
        {
          _serial_calls.erase(_serial_calls.begin());
          _serial_dispatched = true;
          return true;
        }
        owner = lookup(_heap.classOf(runnable), "run", "()V", code);
      }
      if (!owner || (code.access & 8) || _top >= MAX_SLOTS) [[unlikely]]
      {
        log_e("JME: не вдалося викликати Runnable.run для Display.callSerially");
        return false;
      }

      _slots[_top++] = runnable;
      _serial_calls.erase(_serial_calls.begin());
      _serial_dispatched = true;
      return enter(*owner, "run", code, 1);
    }

    if (_stage == Stage::PAINT && !_media_events.empty())
    {
      _serial_dispatched = false;
      return dispatchMedia();
    }

    if (_stage == Stage::PAINT && _current.kind == Kind::OBJECT)
    {
      if (_pressed || _repeat || _held != _delivered)
      {
        _serial_dispatched = false;
        return dispatchKey();
      }

      if (_event_count)
      {
        _serial_dispatched = false;
        return dispatchPointer();
      }

      if (!_dirty.empty() && !_paint_depth)
        return paint();
    }

    _status = Status::IDLE;
    return true;
  }

  bool Machine::paint()
  {
    if (_dirty.empty() || _paint_depth || _stage == Stage::STOP)
      return true;

    _paint_clip = _dirty;
    _dirty = {};
    for (auto& call : _serial_calls)
      call.repaint_pending = false;
    _initial_repaint = false;
    MethodCode code;
    const ClassFile* owner = lookup(_heap.classOf(_current), "paint", "(Ljavax/microedition/lcdui/Graphics;)V", code);
    if (!owner && instanceOf(_current, GAME_CANVAS))
      return flushCanvas(_current, _paint_clip);

    if (!owner || (code.access & 8) || _top > MAX_SLOTS - 2)
      return false;

    _screen = {{}, 0, 0, 0, _paint_clip};
    _slots[_top++] = _current;
    _slots[_top++] = {UINT32_MAX, Kind::PEN};
    if (!enter(*owner, "paint", code, 2))
      return false;

    _paint_depth = _depth;
    _paint_owner = _active;
    if (!_active && !_workers.empty())
    {
      _paint_ticks = 1;
      _next_worker = 1;
    }
#if JME_DIAGNOSTICS_ENABLED
    _diagnostics.startPaint();
#endif
    return true;
  }

  void Machine::requestStop()
  {
    if (_status == Status::ERROR || _status == Status::FINISHED || _stage == Stage::STOP)
      return;

    const bool started = _stage == Stage::PAINT;
    if (_active)
      swapStack(*_active);

    _monitors.clear();
    _blocked = {};
    _main_wait = {};
    _main_interrupted = false;
    _main_sleeping = false;
    _main_interrupt_exception = false;
    _paint_owner = nullptr;
    _workers.clear();
    _media_events.clear();
    _serial_calls.clear();
    _bluetooth_service_listener = {};
    _bluetooth_service_phase = 0;
    _bluetooth_listener = {};
    _bluetooth_inquiry_ready = false;
    _player = {};
    _graphics3d = {};
    _m3g_lights.clear();
    _runtime = {};
    _effect_player = {};
    _amr_decoder.reset();
    _wake = 0;
    _pace_until = 0;
    _stage = Stage::STOP;
    _synth.reset();
    _tone_duration = 0;
    _paint_depth = 0;
    _paint_ticks = 0;
    _worker_credit = 0;
    _depth = 0;
    _top = 0;
    _status = Status::FINISHED;
    if (!started)
      return;

    MethodCode code;
    const ClassFile* owner = lookup(_entry, "destroyApp", "(Z)V", code);
    if (!owner)
      return;

    _slots[_top++] = _app;
    _slots[_top++] = {1, Kind::INT};
    _status = !(code.access & 8) && enter(*owner, "destroyApp", code, 2) ? Status::RUNNING : Status::ERROR;
  }

  void Machine::swapStack(Worker& worker)
  {
    _frames.swap(worker.frames);
    _slots.swap(worker.slots);
    std::swap(_depth, worker.depth);
    std::swap(_top, worker.top);
    std::swap(_wake, worker.wake);
    std::swap(_pace_until, worker.pace_until);
    std::swap(_blocked, worker.blocked);
    _active = _active ? nullptr : &worker;
  }

  bool Machine::monitorAvailable(Slot object, const Worker* worker) const
  {
    if (object.kind == Kind::EMPTY)
      return true;

    for (const auto& monitor : _monitors)
      if (monitor.object.kind == object.kind && monitor.object.bits == object.bits)
        return monitor.owner == worker;

    return true;
  }

  bool Machine::acquireMonitor(Slot object)
  {
    for (auto& monitor : _monitors)
    {
      if (monitor.object.kind != object.kind || monitor.object.bits != object.bits)
        continue;
      if (monitor.owner != _active || monitor.depth == UINT32_MAX)
        return false;

      ++monitor.depth;
      return true;
    }
    _monitors.push_back({_active, object, 1});
    return true;
  }

  bool Machine::releaseMonitor(Slot object)
  {
    for (auto it = _monitors.begin(); it != _monitors.end(); ++it)
    {
      if (it->object.kind != object.kind || it->object.bits != object.bits)
        continue;
      if (it->owner != _active)
        return false;

      if (!--it->depth)
      {
        _monitors.erase(it);
        if (_pace_until > _now && (!_paint_depth || _paint_owner != _active) &&
            std::none_of(_monitors.begin(), _monitors.end(), [&](const Monitor& monitor)
                         { return monitor.owner == _active; }))
          _yielded = true;
      }
      return true;
    }
    return false;
  }

  bool Machine::waitReady(const WaitState& wait, const Worker* worker) const
  {
    return wait.object.kind == Kind::EMPTY ||
        ((wait.notified || _now >= wait.deadline || wait.interrupted) &&
         monitorAvailable(wait.object, worker));
  }

  bool Machine::resumeWait(WaitState& wait)
  {
    if (wait.object.kind == Kind::EMPTY)
      return true;
    if (!acquireMonitor(wait.object))
      return false;

    for (auto& monitor : _monitors)
      if (monitor.object.kind == wait.object.kind && monitor.object.bits == wait.object.bits)
      {
        monitor.depth = wait.depth;
        const bool interrupted_wait = wait.interrupted;
        wait = {};
        bool& interrupted = _active ? _active->interrupted : _main_interrupted;
        if (interrupted_wait)
        {
          interrupted = false;
          (_active ? _active->interrupt_exception : _main_interrupt_exception) = true;
        }
        return true;
      }
    return false;
  }

  bool Machine::selectWorker()
  {
    if (_active)
      swapStack(*_active);

    _workers.erase(std::remove_if(_workers.begin(), _workers.end(), [](const auto& worker)
                                  { return worker->cancelled && !worker->depth; }),
                   _workers.end());

    const auto paced = [&](const Worker* worker, uint64_t until)
    {
      return until > _now && !(_paint_depth && _paint_owner == worker) &&
          std::none_of(_monitors.begin(), _monitors.end(), [&](const Monitor& monitor)
                       { return monitor.owner == worker; });
    };

    if (_workers.empty())
    {
      if (_wake > _now || paced(nullptr, _pace_until) ||
          !monitorAvailable(_blocked, nullptr) || !waitReady(_main_wait, nullptr))
        return false;

      return resumeWait(_main_wait);
    }

    if (_paint_depth)
    {
      if (!_paint_owner)
      {
        if (_wake <= _now && monitorAvailable(_blocked, nullptr) && waitReady(_main_wait, nullptr))
        {
          if (_paint_ticks < 6)
            ++_paint_ticks;
          _next_worker = 1;
          return resumeWait(_main_wait);
        }
      }
      else if (_paint_owner->wake <= _now && monitorAvailable(_paint_owner->blocked, _paint_owner) &&
               waitReady(_paint_owner->wait, _paint_owner))
      {
        swapStack(*_paint_owner);
        return resumeWait(_paint_owner->wait);
      }
    }
    else if (_paint_ticks)
    {
      _worker_credit = _paint_ticks;
      _paint_ticks = 0;
    }

    const auto mainReady = [&]() -> bool
    {
      return _wake <= _now && !paced(nullptr, _pace_until) && monitorAvailable(_blocked, nullptr) &&
          waitReady(_main_wait, nullptr) &&
          (_depth || _stage != Stage::PAINT || (!_paint_depth && (!_dirty.empty() || !_serial_calls.empty())) ||
           _event_count || !_media_events.empty() || _bluetooth_inquiry_ready || _pressed || _repeat || _held != _delivered);
    };

    const bool defer_paint = !_paint_depth && _worker_credit && !_depth && _stage == Stage::PAINT &&
        _serial_calls.empty() && !_event_count && _media_events.empty() && !_bluetooth_inquiry_ready &&
        !_pressed && !_repeat && _held == _delivered;

    for (size_t i = 0; i <= _workers.size(); ++i)
    {
      if (_next_worker > _workers.size())
        _next_worker = 0;

      const uint8_t index = _next_worker++;
      if (!index)
      {
        if (!defer_paint && mainReady())
          return resumeWait(_main_wait);

        continue;
      }

      Worker& worker = *_workers[index - 1];
      if (worker.wake > _now || paced(&worker, worker.pace_until) ||
          !monitorAvailable(worker.blocked, &worker) || !waitReady(worker.wait, &worker))
        continue;

      if (worker.timer && !worker.depth)
      {
        // Один Timer обслуговує задачі послідовно, навіть коли run() спить.
        const bool blocked = std::any_of(_workers.begin(), _workers.end(), [&](const auto& other)
                                         { return other->timer && other->owner.bits == worker.owner.bits &&
                                               (other->depth || other->wake < worker.wake); });
        if (blocked)
          continue;
      }

      if (!worker.slots)
      {
        worker.slots.reset(allocateStack());
        if (!worker.slots) [[unlikely]]
        {
          log_e("JME: недостатньо пам'яті для стека run()");
          _status = Status::ERROR;
          return false;
        }
        worker.frames.reset(new Frame[MAX_FRAMES]);
      }

      if (_worker_credit)
        --_worker_credit;
      swapStack(worker);
      if (!resumeWait(worker.wait))
        return false;
      if (!_depth)
      {
        worker.next_run = (worker.fixed_rate ? _wake : _now) + worker.period;
        if (worker.timer && !worker.period)
          _heap.field(worker.receiver, 0)->bits = 2;

        MethodCode code;
        const ClassFile* owner = lookup(_heap.classOf(worker.receiver), "run", "()V", code);
        _slots[_top++] = worker.receiver;
        if (!owner || (code.access & 8) || !enter(*owner, "run", code, 1)) [[unlikely]]
        {
          log_e("JME: не вдалося викликати run()V");
          _status = Status::ERROR;
          return false;
        }
      }
      return true;
    }

    if (defer_paint)
    {
      _worker_credit = 0;
      if (mainReady())
        return resumeWait(_main_wait);
    }
    return false;
  }

  bool Machine::isPainting() const
  {
    return _paint_depth != 0;
  }

  Machine::Status Machine::tick()
  {
    if (_status == Status::FRAME_READY || _status == Status::IDLE)
      _status = Status::RUNNING;

    const unsigned long started = millis();
    if (_status == Status::RUNNING && _stage != Stage::STOP && (_bluetooth_inquiry_ready || _bluetooth_service_phase) &&
        !scheduleBluetoothInquiry()) [[unlikely]]
    {
      log_e("JME: не вдалося передати подію пошуку Bluetooth");
      _status = Status::ERROR;
    }
    _now += static_cast<uint32_t>(started) - static_cast<uint32_t>(_now);
    if (_player.kind == Kind::OBJECT && _status == Status::RUNNING)
      updateMidi();
    if (_effect_player.kind == Kind::OBJECT && _status == Status::RUNNING)
      updateEffect();

    if (_tone_duration && started - _tone_start >= _tone_duration)
    {
      _synth->stopAllSound();
      _synth->setMasterVolume(_effect_player.kind == Kind::OBJECT ? _volume * 0.01f : 0.0f);
      _tone_duration = 0;
    }

    _yielded = false;
    if (_status == Status::RUNNING && !selectWorker() && _status != Status::ERROR)
    {
#if JME_DIAGNOSTICS_ENABLED
      ++_diagnostics.idle_ticks;
#endif
      _status = Status::IDLE;
      if (_frame_delay_ms && _stage != Stage::STOP)
        delay(1);
    }


    if (_status == Status::RUNNING)
    {
      bool& sleeping = _active ? _active->sleeping : _main_sleeping;
      bool& pending = _active ? _active->interrupt_exception : _main_interrupt_exception;
      sleeping = false;
      if (pending)
      {
        pending = false;
        if (!raiseException("java/lang/InterruptedException")) [[unlikely]]
        {
          log_e("JME: необроблений InterruptedException");
          _status = Status::ERROR;
        }
      }
    }

#if JME_DIAGNOSTICS_ENABLED
    const uint32_t diag_loop_started = diagnosticMicros();
#endif
    runSlice(started);
    if (_yielded && _active)
      _worker_credit = 0;

#if JME_DIAGNOSTICS_ENABLED
    if (_yielded)
      ++_diagnostics.yielded_ticks;
    _diagnostics.loop_us += static_cast<uint32_t>(diagnosticMicros()) - diag_loop_started;
    const uint32_t diag_now = millis();
    if (diag_now - _diagnostics.period_ms >= 5000)
    {
      _diagnostics.report(diag_now);
      _heap.logDiagnostics();
      _jar.allocationDiagnostics().report();
    }
#endif

    // IDLE у JmeContext зупиняє опитування VM до наступного кадру GUI.
    if (_status == Status::IDLE && (_wake > _now || _pace_until > _now || _main_wait.object.kind != Kind::EMPTY || !_workers.empty() || _player.kind == Kind::OBJECT || _effect_player.kind == Kind::OBJECT))
      _status = Status::RUNNING;

    if (_outside_screen_drawn && !_paint_depth)
    {
      if (_status == Status::RUNNING || _status == Status::IDLE)
        _status = Status::FRAME_READY;
      if (_status == Status::FRAME_READY)
        _outside_screen_drawn = false;
    }

    if (_status == Status::FINISHED || _status == Status::ERROR)
    {
      _synth.reset();
      _amr_decoder.reset();
      _effect_player = {};
      _tone_duration = 0;
    }

    return _status;
  }

  static bool compare(uint8_t condition, int32_t left, int32_t right);
  static uint64_t longBits(const Slot* value);
  static void setLong(Slot* value, uint64_t bits);

  JME_IRAM_ATTR void Machine::runSlice(unsigned long started)
  {
    Slot* const slots = _slots.get();
    Frame* frame = nullptr;
    const uint8_t* code = nullptr;
    ResolvedEntry* pool = nullptr;
    Slot* locals = nullptr;
    Slot* stack_base = nullptr;
    Slot* sp = nullptr;
    uint32_t pc = 0;
    uint32_t code_size = 0;
    bool has_pending = false;
    bool frame_loaded = false;

    const auto reloadFrame = [&]
    {
      frame = &_frames[_depth - 1];
      code = frame->code.bytes;
      code_size = frame->code.size;
      pool = frame->resolved_pool;
      locals = slots + frame->base;
      stack_base = slots + frame->stack;
      sp = slots + _top;
      pc = frame->pc;
      has_pending = (!frame->monitor_acquired && frame->monitor.kind != Kind::EMPTY) ||
                    frame->object_pending || frame->append_pending || frame->image_pending ||
                    frame->stream_op != StreamOp::NONE;
      frame_loaded = true;
    };

    const auto finishWorkerIfDone = [&]() -> bool
    {
      if (_active && !_depth && _status == Status::RUNNING)
      {
        _monitors.erase(std::remove_if(_monitors.begin(), _monitors.end(), [&](const Monitor& monitor)
                                       { return monitor.owner == _active; }),
                        _monitors.end());
        if (!_active->period)
          _active->cancelled = true;
        else
          _wake = _active->next_run;

        swapStack(*_active);
        return true;
      }
      return false;
    };

    static const void* DISPATCH[256] = {
        // 0x00..0x0f
        &&op_nop, &&op_aconst_null, &&op_iconst, &&op_iconst, &&op_iconst, &&op_iconst, &&op_iconst, &&op_iconst,
        &&op_iconst, &&op_lconst, &&op_lconst, &&op_fconst, &&op_fconst, &&op_fconst, &&op_slow, &&op_slow,
        // 0x10..0x1f
        &&op_bipush, &&op_sipush, &&op_slow, &&op_slow, &&op_slow, &&op_iload, &&op_lload, &&op_slow,
        &&op_slow, &&op_aload, &&op_iload_n, &&op_iload_n, &&op_iload_n, &&op_iload_n, &&op_lload_n, &&op_lload_n,
        // 0x20..0x2f
        &&op_lload_n, &&op_lload_n, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow,
        &&op_slow, &&op_slow, &&op_aload_n, &&op_aload_n, &&op_aload_n, &&op_aload_n, &&op_aload_arr, &&op_slow,
        // 0x30..0x3f
        &&op_slow, &&op_slow, &&op_aload_arr, &&op_aload_arr, &&op_aload_arr, &&op_aload_arr, &&op_istore, &&op_lstore,
        &&op_slow, &&op_slow, &&op_astore, &&op_istore_n, &&op_istore_n, &&op_istore_n, &&op_istore_n, &&op_lstore_n,
        // 0x40..0x4f
        &&op_lstore_n, &&op_lstore_n, &&op_lstore_n, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow,
        &&op_slow, &&op_slow, &&op_slow, &&op_astore_n, &&op_astore_n, &&op_astore_n, &&op_astore_n, &&op_astore_arr,
        // 0x50..0x5f
        &&op_slow, &&op_slow, &&op_slow, &&op_astore_arr, &&op_astore_arr, &&op_astore_arr, &&op_astore_arr, &&op_pop,
        &&op_pop2, &&op_dup, &&op_dup_x1, &&op_slow, &&op_dup2, &&op_slow, &&op_slow, &&op_swap,
        // 0x60..0x6f
        &&op_iadd, &&op_lalu, &&op_slow, &&op_slow, &&op_isub, &&op_lalu, &&op_slow, &&op_slow,
        &&op_imul, &&op_lalu, &&op_slow, &&op_slow, &&op_idiv_rem, &&op_lalu, &&op_slow, &&op_slow,
        // 0x70..0x7f
        &&op_idiv_rem, &&op_lalu, &&op_slow, &&op_slow, &&op_ineg, &&op_lneg, &&op_slow, &&op_slow,
        &&op_ishl, &&op_lshift, &&op_ishr, &&op_lshift, &&op_iushr, &&op_lshift, &&op_iand, &&op_lalu,
        // 0x80..0x8f
        &&op_ior, &&op_lalu, &&op_ixor, &&op_lalu, &&op_iinc, &&op_i2l, &&op_slow, &&op_slow,
        &&op_l2i, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow,
        // 0x90..0x9f
        &&op_slow, &&op_i2b, &&op_i2c, &&op_i2s, &&op_lcmp, &&op_slow, &&op_slow, &&op_slow,
        &&op_slow, &&op_ifz, &&op_ifz, &&op_ifz, &&op_ifz, &&op_ifz, &&op_ifz, &&op_if_icmp,
        // 0xa0..0xaf
        &&op_if_icmp, &&op_if_icmp, &&op_if_icmp, &&op_if_icmp, &&op_if_icmp, &&op_if_acmp, &&op_if_acmp, &&op_goto,
        &&op_slow, &&op_slow, &&op_tableswitch, &&op_slow, &&op_ireturn, &&op_lreturn, &&op_slow, &&op_slow,
        // 0xb0..0xbf
        &&op_areturn, &&op_return, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow,
        &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_arraylength, &&op_slow,
        // 0xc0..0xcf
        &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_ifnull, &&op_ifnull,
        &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow,
        // 0xd0..0xdf
        &&op_getfield_q, &&op_putfield_q, &&op_getstatic_q, &&op_putstatic_q, &&op_ldc_int_q, &&op_ldc_int_w_q, &&op_new_q, &&op_invokestatic_q,
        &&op_invokespecial_q, &&op_invokevirtual_q, &&op_graphics_q, &&op_native_virtual_q, &&op_native_static_q, &&op_checkcast_q, &&op_instanceof_q, &&op_ldc2_w_q,
        // 0xe0..0xef
        &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow,
        &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow,
        // 0xf0..0xff
        &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow,
        &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow, &&op_slow};

    uint32_t i = 0;
    uint32_t next_time_check = 1024u;
    uint32_t burst_limit = 0;
    uint32_t burst = 0;
    uint8_t op = 0;
    while (i < TICK_BUDGET && _status == Status::RUNNING && !_yielded)
    {
      if (i >= next_time_check)
      {
        next_time_check = i + 1024u;
        const unsigned long now = millis();
        if (_player.kind == Kind::OBJECT && static_cast<uint32_t>(now) != static_cast<uint32_t>(_now))
        {
          _now += static_cast<uint32_t>(now) - static_cast<uint32_t>(_now);
          updateMidi();
        }
        if (now - started >= TICK_MS)
        {
#if JME_DIAGNOSTICS_ENABLED
          ++_diagnostics.timed_ticks;
#endif
          break;
        }
      }

      if (!_depth)
      {
        frame_loaded = false;
        if (!advance()) [[unlikely]]
        {
          log_e("JME: помилка життєвого циклу MIDlet");
          _status = Status::ERROR;
        }
        if (_status == Status::IDLE && !_workers.empty())
        {
          _status = Status::RUNNING;
          break;
        }
        ++i;
        continue;
      }

      if (!frame_loaded) [[unlikely]]
        reloadFrame();

      if (has_pending || pc >= code_size) [[unlikely]]
      {
        ++i;
        goto slow_path_direct;
      }

      burst_limit = std::min<uint32_t>(256u, TICK_BUDGET - i);
      burst = burst_limit;

    next_op:
      if (!burst--) [[unlikely]]
      {
        i += burst_limit;
        continue;
      }
      op = code[pc];
#if JME_DIAGNOSTICS_ENABLED
      ++_diagnostics.steps;
      {
        const uint8_t diag_op = op >= OP_GETFIELD_Q && op <= OP_LDC2_W_Q ? UNQUICKEN[op - OP_GETFIELD_Q] : op;
        _diagnostics.sampleVmOpcode(frame->owner, code, frame->name, code_size, pc, diag_op);
        if (_paint_depth && _paint_owner == _active)
          _diagnostics.sampleOpcode(frame->owner, code, frame->name, code_size, pc, diag_op);
      }
#endif
      goto* DISPATCH[op];

    op_nop:
      ++pc;
      goto next_op;
    op_aconst_null:
      *sp++ = {0, Kind::NIL};
      ++pc;
      goto next_op;
    op_iconst:
      *sp++ = {static_cast<uint32_t>(op - 3), Kind::INT};
      ++pc;
      goto next_op;
    op_lconst:
      sp[0] = {0, Kind::LONG_HIGH};
      sp[1] = {op == 0x0a ? 1u : 0u, Kind::WIDE_LOW};
      sp += 2;
      ++pc;
      goto next_op;
    op_fconst:
      *sp++ = {op == 0x0b ? 0u : (op == 0x0c ? 0x3f800000u : 0x40000000u), Kind::INT};
      ++pc;
      goto next_op;
    op_bipush:
      *sp++ = {static_cast<uint32_t>(static_cast<int8_t>(code[pc + 1])), Kind::INT};
      pc += 2;
      goto next_op;
    op_sipush:
      *sp++ = {static_cast<uint32_t>(static_cast<int16_t>((code[pc + 1] << 8) | code[pc + 2])), Kind::INT};
      pc += 3;
      goto next_op;
    op_iload:
      *sp++ = locals[code[pc + 1]];
      pc += 2;
      goto next_op;
    op_lload:
    {
      const uint8_t idx = code[pc + 1];
      sp[0] = locals[idx];
      sp[1] = locals[idx + 1u];
      sp += 2;
      pc += 2;
      goto next_op;
    }
    op_aload:
      *sp++ = locals[code[pc + 1]];
      pc += 2;
      goto next_op;
    op_iload_n:
      *sp++ = locals[op - 0x1a];
      ++pc;
      goto next_op;
    op_lload_n:
    {
      const uint8_t idx = op - 0x1e;
      sp[0] = locals[idx];
      sp[1] = locals[idx + 1u];
      sp += 2;
      ++pc;
      goto next_op;
    }
    op_aload_n:
      *sp++ = locals[op - 0x2a];
      ++pc;
      goto next_op;
    op_istore:
      locals[code[pc + 1]] = *--sp;
      pc += 2;
      goto next_op;
    op_lstore:
    {
      const uint8_t idx = code[pc + 1];
      sp -= 2;
      locals[idx] = sp[0];
      locals[idx + 1u] = sp[1];
      pc += 2;
      goto next_op;
    }
    op_astore:
      locals[code[pc + 1]] = *--sp;
      pc += 2;
      goto next_op;
    op_istore_n:
      locals[op - 0x3b] = *--sp;
      ++pc;
      goto next_op;
    op_lstore_n:
    {
      const uint8_t idx = op - 0x3f;
      sp -= 2;
      locals[idx] = sp[0];
      locals[idx + 1u] = sp[1];
      ++pc;
      goto next_op;
    }
    op_astore_n:
      locals[op - 0x4b] = *--sp;
      ++pc;
      goto next_op;
    op_aload_arr:
      if (!_heap.accessFast(op, sp - 2)) [[unlikely]]
        goto slow_path;
      --sp;
      ++pc;
      goto next_op;
    op_astore_arr:
      if (!_heap.accessFast(op, sp - 3)) [[unlikely]]
        goto slow_path;
      sp -= 3;
      ++pc;
      goto next_op;
    op_pop:
      --sp;
      ++pc;
      goto next_op;
    op_pop2:
      sp -= 2;
      ++pc;
      goto next_op;
    op_dup:
      *sp = sp[-1];
      ++sp;
      ++pc;
      goto next_op;
    op_dup_x1:
      sp[0] = sp[-1];
      sp[-1] = sp[-2];
      sp[-2] = sp[0];
      ++sp;
      ++pc;
      goto next_op;
    op_dup2:
      sp[0] = sp[-2];
      sp[1] = sp[-1];
      sp += 2;
      ++pc;
      goto next_op;
    op_swap:
      std::swap(sp[-1], sp[-2]);
      ++pc;
      goto next_op;
    op_iadd:
      sp[-2].bits += sp[-1].bits;
      --sp;
      ++pc;
      goto next_op;
    op_isub:
      sp[-2].bits -= sp[-1].bits;
      --sp;
      ++pc;
      goto next_op;
    op_imul:
      sp[-2].bits *= sp[-1].bits;
      --sp;
      ++pc;
      goto next_op;
    op_idiv_rem:
    {
      if (!sp[-1].bits) [[unlikely]]
        goto slow_path;
      const int32_t left = static_cast<int32_t>(sp[-2].bits);
      const int32_t right = static_cast<int32_t>(sp[-1].bits);
      const int32_t res = (left == INT32_MIN && right == -1) ? (op == 0x6c ? INT32_MIN : 0) :
                          (op == 0x6c ? left / right : left % right);
      sp[-2].bits = static_cast<uint32_t>(res);
      --sp;
      ++pc;
      goto next_op;
    }
    op_ineg:
      sp[-1].bits = 0u - sp[-1].bits;
      ++pc;
      goto next_op;
    op_ishl:
      sp[-2].bits <<= sp[-1].bits & 31u;
      --sp;
      ++pc;
      goto next_op;
    op_ishr:
      sp[-2].bits = static_cast<uint32_t>(static_cast<int32_t>(sp[-2].bits) >> (sp[-1].bits & 31u));
      --sp;
      ++pc;
      goto next_op;
    op_iushr:
      sp[-2].bits >>= sp[-1].bits & 31u;
      --sp;
      ++pc;
      goto next_op;
    op_iand:
      sp[-2].bits &= sp[-1].bits;
      --sp;
      ++pc;
      goto next_op;
    op_ior:
      sp[-2].bits |= sp[-1].bits;
      --sp;
      ++pc;
      goto next_op;
    op_ixor:
      sp[-2].bits ^= sp[-1].bits;
      --sp;
      ++pc;
      goto next_op;
    op_iinc:
      locals[code[pc + 1]].bits += static_cast<uint32_t>(static_cast<int8_t>(code[pc + 2]));
      pc += 3;
      goto next_op;
    op_lalu:
    {
      uint64_t left = longBits(sp - 4);
      const uint64_t right = longBits(sp - 2);
      if (op == 0x61)
        left += right;
      else if (op == 0x65)
        left -= right;
      else if (op == 0x69)
        left *= right;
      else if (op == 0x6d || op == 0x71)
      {
        if (!right) [[unlikely]]
          goto slow_path;
        const int64_t a = static_cast<int64_t>(left);
        const int64_t b = static_cast<int64_t>(right);
        left = (a == INT64_MIN && b == -1) ? (op == 0x6d ? static_cast<uint64_t>(INT64_MIN) : 0ull) :
               static_cast<uint64_t>(op == 0x6d ? a / b : a % b);
      }
      else if (op == 0x7f)
        left &= right;
      else if (op == 0x81)
        left |= right;
      else
        left ^= right;
      setLong(sp - 4, left);
      sp -= 2;
      ++pc;
      goto next_op;
    }
    op_lneg:
      setLong(sp - 2, 0ull - longBits(sp - 2));
      ++pc;
      goto next_op;
    op_lshift:
    {
      const uint32_t shift = sp[-1].bits & 63u;
      uint64_t val = longBits(sp - 3);
      if (op == 0x79)
        val <<= shift;
      else if (op == 0x7b)
        val = static_cast<uint64_t>(static_cast<int64_t>(val) >> shift);
      else
        val >>= shift;
      setLong(sp - 3, val);
      --sp;
      ++pc;
      goto next_op;
    }
    op_i2l:
    {
      const int64_t val = static_cast<int32_t>(sp[-1].bits);
      setLong(sp - 1, static_cast<uint64_t>(val));
      ++sp;
      ++pc;
      goto next_op;
    }
    op_l2i:
      sp[-2] = {sp[-1].bits, Kind::INT};
      --sp;
      ++pc;
      goto next_op;
    op_lcmp:
    {
      const int64_t a = static_cast<int64_t>(longBits(sp - 4));
      const int64_t b = static_cast<int64_t>(longBits(sp - 2));
      sp[-4] = {static_cast<uint32_t>((a > b) - (a < b)), Kind::INT};
      sp -= 3;
      ++pc;
      goto next_op;
    }
    op_i2b:
      sp[-1].bits = static_cast<uint32_t>(static_cast<int8_t>(sp[-1].bits));
      ++pc;
      goto next_op;
    op_i2c:
      sp[-1].bits &= 0xffffu;
      ++pc;
      goto next_op;
    op_i2s:
      sp[-1].bits = static_cast<uint32_t>(static_cast<int16_t>(sp[-1].bits));
      ++pc;
      goto next_op;
    op_ifz:
    {
      const int32_t val = static_cast<int32_t>((--sp)->bits);
      pc = compare(op - 0x99, val, 0) ? static_cast<uint32_t>(static_cast<int32_t>(pc) + static_cast<int16_t>((code[pc + 1] << 8) | code[pc + 2])) : pc + 3;
      goto next_op;
    }
    op_if_icmp:
    {
      const int32_t right = static_cast<int32_t>(sp[-1].bits);
      const int32_t left = static_cast<int32_t>(sp[-2].bits);
      sp -= 2;
      pc = compare(op - 0x9f, left, right) ? static_cast<uint32_t>(static_cast<int32_t>(pc) + static_cast<int16_t>((code[pc + 1] << 8) | code[pc + 2])) : pc + 3;
      goto next_op;
    }
    op_if_acmp:
    {
      const bool equal = sp[-2].kind == sp[-1].kind && sp[-2].bits == sp[-1].bits;
      sp -= 2;
      pc = (equal == (op == 0xa5)) ? static_cast<uint32_t>(static_cast<int32_t>(pc) + static_cast<int16_t>((code[pc + 1] << 8) | code[pc + 2])) : pc + 3;
      goto next_op;
    }
    op_goto:
      pc = static_cast<uint32_t>(static_cast<int32_t>(pc) + static_cast<int16_t>((code[pc + 1] << 8) | code[pc + 2]));
      goto next_op;
    op_tableswitch:
    {
      const uint32_t key = sp[-1].bits;
      const uint8_t* table = code + ((pc + 4u) & ~3u);
      const uint32_t low = big32(table + 4);
      const uint32_t offset = (key - low <= big32(table + 8) - low) ? big32(table + 12 + (key - low) * 4) : big32(table);
      const uint32_t target = pc + offset;
      if (target >= code_size || !(frame->boundaries[target >> 3] & (1u << (target & 7)))) [[unlikely]]
        goto slow_path;
      --sp;
      pc = target;
      goto next_op;
    }
    op_ifnull:
    {
      const bool is_null = (--sp)->kind == Kind::NIL;
      pc = (is_null == (op == 0xc6)) ? static_cast<uint32_t>(static_cast<int32_t>(pc) + static_cast<int16_t>((code[pc + 1] << 8) | code[pc + 2])) : pc + 3;
      goto next_op;
    }
    op_lreturn:
    {
      if (frame->monitor_acquired || frame->is_clinit || (_depth == _paint_depth && _paint_owner == _active) || _depth < 2) [[unlikely]]
        goto slow_path;
      const Slot hi = sp[-2];
      const Slot lo = sp[-1];
      _top = frame->base;
      --_depth;
      slots[_top++] = hi;
      slots[_top++] = lo;
      reloadFrame();
      if (has_pending) [[unlikely]]
      {
        i += burst_limit - burst;
        continue;
      }
      goto next_op;
    }
    op_ireturn:
    {
      if (frame->monitor_acquired || frame->is_clinit || (_depth == _paint_depth && _paint_owner == _active) || _depth < 2) [[unlikely]]
        goto slow_path;
      const char rch = frame->result.front();
      Slot res = sp[-1];
      if (rch != 'I') [[unlikely]]
        res.bits = narrowInteger(res.bits, rch);
      _top = frame->base;
      --_depth;
      slots[_top++] = res;
      reloadFrame();
      if (has_pending) [[unlikely]]
      {
        i += burst_limit - burst;
        continue;
      }
      goto next_op;
    }
    op_areturn:
    {
      if (frame->monitor_acquired || frame->is_clinit || (_depth == _paint_depth && _paint_owner == _active) || _depth < 2) [[unlikely]]
        goto slow_path;
      const Slot res = sp[-1];
      _top = frame->base;
      --_depth;
      slots[_top++] = res;
      reloadFrame();
      if (has_pending) [[unlikely]]
      {
        i += burst_limit - burst;
        continue;
      }
      goto next_op;
    }
    op_return:
      if (frame->monitor_acquired || frame->is_clinit || (_depth == _paint_depth && _paint_owner == _active)) [[unlikely]]
        goto slow_path;
      _top = frame->base;
      --_depth;
      if (!_depth) [[unlikely]]
      {
        frame_loaded = false;
        if (finishWorkerIfDone())
          return;
        i += burst_limit - burst;
        continue;
      }
      reloadFrame();
      if (has_pending) [[unlikely]]
      {
        i += burst_limit - burst;
        continue;
      }
      goto next_op;
    op_arraylength:
    {
      uint32_t len = 0;
      if (!_heap.arrayLength(sp[-1], len)) [[unlikely]]
        goto slow_path;
      sp[-1] = {len, Kind::INT};
      ++pc;
      goto next_op;
    }
    op_getfield_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      if (sp[-1].kind != Kind::OBJECT) [[unlikely]]
        goto slow_path;
      const Slot* val = _heap.fieldFast(sp[-1].bits, entry.aux);
      if (!val || val->kind == Kind::EMPTY) [[unlikely]]
        goto slow_path;
      sp[-1] = val[0];
      if (entry.width == 2) [[unlikely]]
        *sp++ = val[1];
      pc += 3;
      goto next_op;
    }
    op_putfield_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      const uint16_t consumed = entry.width + 1u;
      if (sp[-consumed].kind != Kind::OBJECT) [[unlikely]]
        goto slow_path;
      Slot* dst = _heap.fieldFast(sp[-consumed].bits, entry.aux);
      if (!dst || dst->kind == Kind::EMPTY) [[unlikely]]
        goto slow_path;
      sp -= consumed;
      dst[0] = sp[1];
      if (entry.extra) [[unlikely]]
        dst[0].bits = narrowInteger(dst[0].bits, static_cast<char>(entry.extra));
      if (entry.width == 2) [[unlikely]]
        dst[1] = sp[2];
      pc += 3;
      goto next_op;
    }
    op_getstatic_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      const Slot* val = static_cast<const Slot*>(entry.target);
      sp[0] = val[0];
      if (entry.width == 2) [[unlikely]]
        sp[1] = val[1];
      sp += entry.width;
      pc += 3;
      goto next_op;
    }
    op_putstatic_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      sp -= entry.width;
      Slot* dst = static_cast<Slot*>(entry.target);
      dst[0] = sp[0];
      if (entry.extra) [[unlikely]]
        dst[0].bits = narrowInteger(dst[0].bits, static_cast<char>(entry.extra));
      if (entry.width == 2) [[unlikely]]
        dst[1] = sp[1];
      pc += 3;
      goto next_op;
    }
    op_ldc_int_q:
      *sp++ = {pool[code[pc + 1]].aux, Kind::INT};
      pc += 2;
      goto next_op;
    op_ldc_int_w_q:
      *sp++ = {pool[(code[pc + 1] << 8) | code[pc + 2]].aux, Kind::INT};
      pc += 3;
      goto next_op;
    op_ldc2_w_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      sp[0] = {entry.aux, entry.width ? Kind::LONG_HIGH : Kind::DOUBLE_HIGH};
      sp[1] = {static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entry.target)), Kind::WIDE_LOW};
      sp += 2;
      pc += 3;
      goto next_op;
    }
    op_new_q:
    {
      frame->pc = pc;
      _top = static_cast<uint16_t>(sp - slots);
      const Slot obj = createObject(*static_cast<const LoadedClass*>(pool[(code[pc + 1] << 8) | code[pc + 2]].target));
      if (obj.kind != Kind::OBJECT) [[unlikely]]
        goto slow_path;
      *sp++ = obj;
      pc += 3;
      goto next_op;
    }
    op_invokestatic_q:
    {
      const MethodInfo* m = static_cast<const MethodInfo*>(pool[(code[pc + 1] << 8) | code[pc + 2]].target);
      frame->instruction = pc;
      frame->pc = pc + 3;
      _top = static_cast<uint16_t>(sp - slots);
      if (!enterFast(*m)) [[unlikely]]
      {
        frame->pc = pc;
        goto slow_path;
      }
      reloadFrame();
      goto next_op;
    }
    op_invokespecial_q:
    {
      const MethodInfo* m = static_cast<const MethodInfo*>(pool[(code[pc + 1] << 8) | code[pc + 2]].target);
      if (sp[-m->args].kind == Kind::NIL) [[unlikely]]
        goto slow_path;
      frame->instruction = pc;
      frame->pc = pc + 3;
      _top = static_cast<uint16_t>(sp - slots);
      if (!enterFast(*m)) [[unlikely]]
      {
        frame->pc = pc;
        goto slow_path;
      }
      reloadFrame();
      goto next_op;
    }
    op_invokevirtual_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      const MethodInfo* m = static_cast<const MethodInfo*>(entry.target);
      if (sp[-m->args].kind != Kind::OBJECT || _heap.classOf(sp[-m->args]) != entry.cached_class) [[unlikely]]
        goto slow_path;
      frame->instruction = pc;
      frame->pc = pc + 3;
      _top = static_cast<uint16_t>(sp - slots);
      if (!enterFast(*m)) [[unlikely]]
      {
        frame->pc = pc;
        goto slow_path;
      }
      reloadFrame();
      goto next_op;
    }
    op_graphics_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      const auto gop = static_cast<GraphicsOp>(entry.extra);
      if (gop == GraphicsOp::SET_COLOR_1)
      {
        if (sp[-2].kind != Kind::PEN) [[unlikely]]
          goto slow_path;
        GraphicsState* state = sp[-2].bits == UINT32_MAX ? &_screen : _heap.graphics(sp[-2]);
        if (!state) [[unlikely]]
          goto slow_path;
        state->rgb = sp[-1].bits & 0xffffffu;
        state->alpha = 255;
        sp -= 2;
        pc += 3;
        goto next_op;
      }
      if (gop == GraphicsOp::SET_COLOR_3)
      {
        if (sp[-4].kind != Kind::PEN || (sp[-3].bits | sp[-2].bits | sp[-1].bits) > 255u) [[unlikely]]
          goto slow_path;
        GraphicsState* state = sp[-4].bits == UINT32_MAX ? &_screen : _heap.graphics(sp[-4]);
        if (!state) [[unlikely]]
          goto slow_path;
        state->rgb = (sp[-3].bits << 16) | (sp[-2].bits << 8) | sp[-1].bits;
        state->alpha = 255;
        sp -= 4;
        pc += 3;
        goto next_op;
      }
      if (gop == GraphicsOp::TRANSLATE)
      {
        if (sp[-3].kind != Kind::PEN) [[unlikely]]
          goto slow_path;
        GraphicsState* state = sp[-3].bits == UINT32_MAX ? &_screen : _heap.graphics(sp[-3]);
        if (!state) [[unlikely]]
          goto slow_path;
        state->translate_x += sp[-2].bits;
        state->translate_y += sp[-1].bits;
        sp -= 3;
        pc += 3;
        goto next_op;
      }
      frame->instruction = pc;
      frame->pc = pc + 3;
      _top = static_cast<uint16_t>(sp - slots);
#if JME_DIAGNOSTICS_ENABLED
      if (_paint_depth && _paint_owner == _active)
        ++_diagnostics.paint_graphics_calls;
      const uint32_t graphics_started = diagnosticMicros();
#endif
      const bool ok = drawOp(gop, static_cast<uint16_t>(sp - stack_base));
#if JME_DIAGNOSTICS_ENABLED
      _diagnostics.graphics_us += static_cast<uint32_t>(diagnosticMicros()) - graphics_started;
      ++_diagnostics.graphics_calls;
#endif
      if (!ok) [[unlikely]]
      {
        frame->pc = pc;
        goto slow_path;
      }
      if (_depth != static_cast<uint16_t>(frame - _frames.get() + 1) || frame->pc != pc + 3) [[unlikely]]
      {
        if (_depth)
          reloadFrame();
        else
          frame_loaded = false;
        i += burst_limit - burst;
        continue;
      }
      sp = slots + _top;
      pc += 3;
      goto next_op;
    }
    op_native_virtual_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      const auto nop = static_cast<NativeQuickOp>(entry.extra);
      if (nop >= NativeQuickOp::DATA_READ_1 && nop <= NativeQuickOp::DATA_READ_INT)
      {
        const Slot ref = sp[-1];
        if (ref.kind != Kind::OBJECT || _heap.classOf(ref) != entry.cached_class) [[unlikely]]
          goto slow_path;
        const Slot inner = _heap.fieldFast(ref.bits, 0)[0];
        if (inner.kind != Kind::OBJECT || _heap.classOf(inner) != entry.target) [[unlikely]]
          goto slow_path;
        Slot* fields = _heap.fieldFast(inner.bits, 0);
        if (fields[0].kind != Kind::ARRAY || fields[1].kind != Kind::INT) [[unlikely]]
          goto slow_path;
        uint32_t size = 0;
        const uint8_t* bytes = _heap.bytes(fields[0], size);
        const uint32_t limit = entry.width && fields[2].kind == Kind::INT ? std::min(size, fields[2].bits) : size;
        uint32_t& pos = fields[1].bits;
        if (!bytes || pos > limit) [[unlikely]]
          goto slow_path;
        if (nop == NativeQuickOp::DATA_READ_1)
        {
          sp[-1] = {pos < limit ? static_cast<uint32_t>(bytes[pos++]) : UINT32_MAX, Kind::INT};
          pc += 3;
          goto next_op;
        }
        const uint32_t need = nop == NativeQuickOp::DATA_READ_INT ? 4u :
            (nop >= NativeQuickOp::DATA_READ_SHORT ? 2u : 1u);
        if (limit - pos < need) [[unlikely]]
          goto slow_path;
        uint32_t val = 0;
        if (need == 1u)
        {
          val = bytes[pos++];
          if (nop == NativeQuickOp::DATA_READ_BYTE && (val & 0x80u))
            val |= 0xffffff00u;
          else if (nop == NativeQuickOp::DATA_READ_BOOL)
            val = val != 0;
        }
        else if (need == 2u)
        {
          val = (static_cast<uint32_t>(bytes[pos]) << 8) | bytes[pos + 1];
          pos += 2;
          if (nop == NativeQuickOp::DATA_READ_SHORT && (val & 0x8000u))
            val |= 0xffff0000u;
        }
        else
        {
          val = (static_cast<uint32_t>(bytes[pos]) << 24) | (static_cast<uint32_t>(bytes[pos + 1]) << 16) |
                (static_cast<uint32_t>(bytes[pos + 2]) << 8) | bytes[pos + 3];
          pos += 4;
        }
        sp[-1] = {val, Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::STREAM_READ_1)
      {
        const Slot ref = sp[-1];
        if (ref.kind != Kind::OBJECT || _heap.classOf(ref) != entry.cached_class) [[unlikely]]
          goto slow_path;
        Slot* fields = _heap.fieldFast(ref.bits, 0);
        if (fields[0].kind != Kind::ARRAY || fields[1].kind != Kind::INT) [[unlikely]]
          goto slow_path;
        uint32_t size = 0;
        const uint8_t* bytes = _heap.bytes(fields[0], size);
        const uint32_t limit = entry.width && fields[2].kind == Kind::INT ? std::min(size, fields[2].bits) : size;
        uint32_t& pos = fields[1].bits;
        if (!bytes || pos > limit) [[unlikely]]
          goto slow_path;
        sp[-1] = {pos < limit ? static_cast<uint32_t>(bytes[pos++]) : UINT32_MAX, Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::IMAGE_GET_WIDTH || nop == NativeQuickOp::IMAGE_GET_HEIGHT)
      {
        const ImageData img = _heap.image(sp[-1]);
        if (!img.pixels) [[unlikely]]
          goto slow_path;
        sp[-1] = {nop == NativeQuickOp::IMAGE_GET_WIDTH ? img.width : img.height, Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::CANVAS_GET_WIDTH)
      {
        const Slot ref = sp[-1];
        if (ref.kind != Kind::OBJECT || _heap.classOf(ref) != entry.cached_class) [[unlikely]]
          goto slow_path;
        sp[-1] = {_width, Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::CANVAS_GET_HEIGHT)
      {
        const Slot ref = sp[-1];
        if (ref.kind != Kind::OBJECT || _heap.classOf(ref) != entry.cached_class) [[unlikely]]
          goto slow_path;
        uint16_t h = _height;
        if (entry.width && _height > COMMAND_HEIGHT)
        {
          const Slot* f = _heap.fieldFast(ref.bits, entry.width == 2u ? 2u : 0u);
          if (f && !f[2].bits && (entry.width != 2u || f[1].kind == Kind::ARRAY))
            h = _height - COMMAND_HEIGHT;
        }
        sp[-1] = {h, Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::RANDOM_NEXT_INT_0)
      {
        const Slot ref = sp[-1];
        if (ref.kind != Kind::OBJECT || _heap.classOf(ref) != entry.cached_class) [[unlikely]]
          goto slow_path;
        Slot* seed = _heap.fieldFast(ref.bits, 0);
        if (!seed || seed[0].kind != Kind::LONG_HIGH || seed[1].kind != Kind::WIDE_LOW) [[unlikely]]
          goto slow_path;
        const uint64_t next = (longBits(seed) * 0x5deece66dULL + 11ULL) & ((1ULL << 48) - 1);
        setLong(seed, next);
        sp[-1] = {static_cast<uint32_t>(next >> 16), Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::RANDOM_NEXT_INT_1)
      {
        const Slot ref = sp[-2];
        const uint32_t bound = sp[-1].bits;
        if (ref.kind != Kind::OBJECT || _heap.classOf(ref) != entry.cached_class || !bound || bound > INT32_MAX) [[unlikely]]
          goto slow_path;
        Slot* seed = _heap.fieldFast(ref.bits, 0);
        if (!seed || seed[0].kind != Kind::LONG_HIGH || seed[1].kind != Kind::WIDE_LOW) [[unlikely]]
          goto slow_path;
        uint64_t s = longBits(seed);
        uint32_t val;
        if (!(bound & (bound - 1)))
        {
          s = (s * 0x5deece66dULL + 11ULL) & ((1ULL << 48) - 1);
          val = static_cast<uint32_t>((static_cast<uint64_t>(bound) * static_cast<uint32_t>(s >> 17)) >> 31);
        }
        else
        {
          uint32_t bits;
          do
          {
            s = (s * 0x5deece66dULL + 11ULL) & ((1ULL << 48) - 1);
            bits = static_cast<uint32_t>(s >> 17);
            val = bits % bound;
          } while (bits - val + (bound - 1) >= 0x80000000u);
        }
        setLong(seed, s);
        sp[-2] = {val, Kind::INT};
        --sp;
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::VECTOR_ELEMENT_AT)
      {
        const Slot ref = sp[-2];
        if (ref.kind != Kind::OBJECT || _heap.classOf(ref) != entry.cached_class) [[unlikely]]
          goto slow_path;
        const Slot* fields = _heap.fieldFast(ref.bits, 0);
        const uint32_t idx = sp[-1].bits;
        if (fields[1].kind != Kind::INT || idx >= fields[1].bits || fields[0].kind != Kind::ARRAY) [[unlikely]]
          goto slow_path;
        uint32_t cap = 0;
        const Slot* data = _heap.references(fields[0], cap);
        if (!data || idx >= cap) [[unlikely]]
          goto slow_path;
        sp[-2] = data[idx];
        --sp;
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::VECTOR_SIZE || nop == NativeQuickOp::VECTOR_IS_EMPTY)
      {
        const Slot ref = sp[-1];
        if (ref.kind != Kind::OBJECT || _heap.classOf(ref) != entry.cached_class) [[unlikely]]
          goto slow_path;
        const Slot* fields = _heap.fieldFast(ref.bits, 0);
        if (fields[1].kind != Kind::INT) [[unlikely]]
          goto slow_path;
        sp[-1] = {nop == NativeQuickOp::VECTOR_SIZE ? fields[1].bits : (fields[1].bits == 0 ? 1u : 0u), Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::STRING_LENGTH)
      {
        if (sp[-1].kind != Kind::STRING) [[unlikely]]
          goto slow_path;
        sp[-1] = {static_cast<uint32_t>(_heap.stringValue(sp[-1]).size()), Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::STRING_CHAR_AT)
      {
        if (sp[-2].kind != Kind::STRING) [[unlikely]]
          goto slow_path;
        const auto text = _heap.stringValue(sp[-2]);
        const uint32_t idx = sp[-1].bits;
        if (idx >= text.size()) [[unlikely]]
          goto slow_path;
        sp[-2] = {text[idx], Kind::INT};
        --sp;
        pc += 3;
        goto next_op;
      }
      goto slow_path;
    }
    op_native_static_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      const auto nop = static_cast<NativeQuickOp>(entry.extra);
      if (nop == NativeQuickOp::MATH_ABS_I)
      {
        const int32_t v = static_cast<int32_t>(sp[-1].bits);
        sp[-1].bits = v < 0 ? 0u - sp[-1].bits : sp[-1].bits;
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::MATH_MIN_I)
      {
        const int32_t a = static_cast<int32_t>(sp[-2].bits);
        const int32_t b = static_cast<int32_t>(sp[-1].bits);
        sp[-2].bits = static_cast<uint32_t>(a < b ? a : b);
        --sp;
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::MATH_MAX_I)
      {
        const int32_t a = static_cast<int32_t>(sp[-2].bits);
        const int32_t b = static_cast<int32_t>(sp[-1].bits);
        sp[-2].bits = static_cast<uint32_t>(a > b ? a : b);
        --sp;
        pc += 3;
        goto next_op;
      }
      if (nop == NativeQuickOp::THREAD_YIELD)
      {
        pc += 3;
        const bool other_ready = _workers.size() > 1 || (!_active && !_workers.empty()) ||
            (_active && (_stage != Stage::PAINT || !_dirty.empty() || !_serial_calls.empty() ||
                         _event_count || !_media_events.empty() || _bluetooth_inquiry_ready ||
                         _pressed || _repeat || _held != _delivered || _active->depth));
        if (other_ready)
        {
          _yielded = true;
          frame->pc = pc;
          _top = static_cast<uint16_t>(sp - slots);
          i += burst_limit - burst;
          break;
        }
        goto next_op;
      }
      goto slow_path;
    }
    op_checkcast_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      const Slot v = sp[-1];
      if (v.kind == Kind::NIL || (v.kind == Kind::OBJECT && _heap.classOf(v) == entry.cached_class)) [[likely]]
      {
        pc += 3;
        goto next_op;
      }
      goto slow_path;
    }
    op_instanceof_q:
    {
      const ResolvedEntry& entry = pool[(code[pc + 1] << 8) | code[pc + 2]];
      const Slot v = sp[-1];
      if (v.kind == Kind::NIL)
      {
        sp[-1] = {0, Kind::INT};
        pc += 3;
        goto next_op;
      }
      if (v.kind == Kind::OBJECT && _heap.classOf(v) == entry.cached_class) [[likely]]
      {
        sp[-1] = {1, Kind::INT};
        pc += 3;
        goto next_op;
      }
      goto slow_path;
    }
    op_slow:
    slow_path:
      i += burst_limit - burst;
    slow_path_direct:
      frame->pc = pc;
      _top = static_cast<uint16_t>(sp - slots);
      {
        const uint32_t err_pc = frame->image_pending || frame->object_pending || frame->append_pending || frame->stream_op != StreamOp::NONE ? frame->instruction : frame->pc;
#if JME_DIAGNOSTICS_ENABLED
        const ClassFile* slow_owner = frame->owner;
        const uint8_t* slow_code = frame->code.bytes;
        const uint32_t slow_size = frame->code.size;
        const uint8_t slow_raw = err_pc < slow_size ? slow_code[err_pc] : 0;
        const uint8_t slow_op = slow_raw >= OP_GETFIELD_Q && slow_raw <= OP_LDC2_W_Q ? UNQUICKEN[slow_raw - OP_GETFIELD_Q] : slow_raw;
        const uint32_t slow_started = diagnosticMicros();
#endif
        const bool step_ok = step(*frame);
#if JME_DIAGNOSTICS_ENABLED
        const uint32_t slow_elapsed = static_cast<uint32_t>(diagnosticMicros()) - slow_started;
        std::string_view slow_call_owner;
        std::string_view slow_call_name;
        if (slow_op >= 0xb6 && slow_op <= 0xb9 && err_pc + 2 < slow_size)
        {
          const MemberRef m = slow_owner->memberRef((slow_code[err_pc + 1] << 8) | slow_code[err_pc + 2], slow_op);
          slow_call_owner = m.owner;
          slow_call_name = m.name;
        }
        _diagnostics.recordSlowPath(slow_op, slow_elapsed, slow_call_owner, slow_call_name);
#endif
        if (!step_ok) [[unlikely]]
        {
          const auto owner = frame->owner->getName();
          const uint8_t raw_op = err_pc < frame->code.size ? frame->code.bytes[err_pc] : 0;
          const uint8_t op = raw_op >= OP_GETFIELD_Q && raw_op <= OP_LDC2_W_Q ? UNQUICKEN[raw_op - OP_GETFIELD_Q] : raw_op;
          log_e("JME: %.*s.%.*s pc=%u opcode=0x%02x", static_cast<int>(owner.size()), owner.data(),
                static_cast<int>(frame->name.size()), frame->name.data(), err_pc, op);
          log_e("JME: стек: глибина=%u/%u, операндів=%u, слоти=%u/%u", static_cast<unsigned>(_depth),
                static_cast<unsigned>(MAX_FRAMES), static_cast<unsigned>(_top >= frame->stack ? _top - frame->stack : 0),
                static_cast<unsigned>(_top), static_cast<unsigned>(MAX_SLOTS));
          if (op >= 0xb2 && op <= 0xb9 && err_pc + 2 < frame->code.size)
          {
            const uint8_t* p = frame->code.bytes + err_pc;
            const MemberRef member = frame->owner->memberRef((p[1] << 8) | p[2], op);
            if (!member.owner.empty() && !member.name.empty() && !member.descriptor.empty())
              log_e("JME: %.*s.%.*s %.*s", static_cast<int>(member.owner.size()), member.owner.data(),
                    static_cast<int>(member.name.size()), member.name.data(),
                    static_cast<int>(member.descriptor.size()), member.descriptor.data());
          }
          else if ((op == 0xbb || op == 0xbd || op == 0xc0 || op == 0xc1 || op == 0xc5) && err_pc + 2 < frame->code.size)
          {
            const uint8_t* p = frame->code.bytes + err_pc;
            const auto type = frame->owner->className((p[1] << 8) | p[2]);
            if (!type.empty())
              log_e("JME: тип операції: %.*s", static_cast<int>(type.size()), type.data());
          }
          _status = Status::ERROR;
          return;
        }
      }
      if (finishWorkerIfDone())
        return;
      if (_depth)
        reloadFrame();
      else
        frame_loaded = false;
    }

    if (frame_loaded && _depth)
    {
      frame->pc = pc;
      _top = static_cast<uint16_t>(sp - slots);
    }
  }

  static bool compare(uint8_t condition, int32_t left, int32_t right)
  {
    switch (condition)
    {
      case 0:
        return left == right;
      case 1:
        return left != right;
      case 2:
        return left < right;
      case 3:
        return left >= right;
      case 4:
        return left > right;
      default:
        return left <= right;
    }
  }

  static bool arithmetic(uint8_t op, uint32_t& left, uint32_t right)
  {
    const int32_t a = static_cast<int32_t>(left);
    const int32_t b = static_cast<int32_t>(right);
    switch (op)
    {
      case 0x60:
        left += right;
        break;
      case 0x64:
        left -= right;
        break;
      case 0x68:
        left *= right;
        break;
      case 0x6c:
      case 0x70:
        if (!b)
          return false;

        if (a == INT32_MIN && b == -1)
          left = op == 0x6c ? left : 0;
        else
          left = op == 0x6c ? a / b : a % b;
        break;
      case 0x78:
        left <<= right & 31;
        break;
      case 0x7a:
        left = a >> (right & 31);
        break;
      case 0x7c:
        left >>= right & 31;
        break;
      case 0x7e:
        left &= right;
        break;
      case 0x80:
        left |= right;
        break;
      case 0x82:
        left ^= right;
        break;
      default:
        return false;
    }
    return true;
  }

  static uint64_t longBits(const Slot* value)
  {
    return (static_cast<uint64_t>(value[0].bits) << 32) | value[1].bits;
  }

  static void setLong(Slot* value, uint64_t bits)
  {
    value[0] = {static_cast<uint32_t>(bits >> 32), Kind::LONG_HIGH};
    value[1] = {static_cast<uint32_t>(bits), Kind::WIDE_LOW};
  }

  bool Machine::schedule(MemberRef method, const Slot* args, Slot& result)
  {
    const auto [owner, name, signature] = method;
    if (owner == THREAD && name == "yield" && signature == "()V")
    {
      _yielded = true;
      return true;
    }

    _now += static_cast<uint32_t>(millis()) - static_cast<uint32_t>(_now);
    if (owner == THREAD && name == "sleep" && signature == "(J)V")
    {
      const uint64_t duration = longBits(args);
      if (duration > INT64_MAX)
        return false;

      _wake = _now + duration;
      (_active ? _active->sleeping : _main_sleeping) = true;
      _yielded = true;
      return true;
    }

    Slot* state = _heap.field(args[0], 0);
    if (!state)
      return false;

    if (name == "<init>")
    {
      if (state->kind != Kind::EMPTY)
        return false;

      if (owner == THREAD)
      {
        if (signature != "()V" && signature != "(Ljava/lang/Runnable;)V")
          return false;

        state[1] = signature == "()V" ? Slot{0, Kind::NIL} : args[1];
        const Slot parent = _active ? ((_active->timer || _active->bluetooth_callback) ? _active->thread : _active->owner) : _main_thread;
        const Slot* priority = _heap.field(parent, 2);
        state[2] = {priority && priority->kind == Kind::INT ? priority->bits : 5u, Kind::INT};
      }
      else if (signature != "()V" && !(owner == TIMER && signature == "(Z)V"))
      {
        return false;
      }
      *state = {0, Kind::INT};
      return true;
    }

    if (state->kind != Kind::INT)
      return false;

    if (owner == TIMER && name == "cancel" && signature == "()V")
    {
      state->bits = 1;
      for (const auto& worker : _workers)
        if (worker->timer && worker->owner.bits == args[0].bits)
          worker->cancelled = true;

      return true;
    }
    if (owner == TIMER_TASK && name == "cancel" && signature == "()Z")
    {
      result = {0, Kind::INT};
      for (const auto& worker : _workers)
        if (worker->timer && worker->receiver.bits == args[0].bits && !worker->cancelled)
        {
          result.bits = state->bits == 1;
          worker->cancelled = true;
        }

      state->bits = 2;
      return true;
    }

    if (state->bits || _stage == Stage::STOP || _workers.size() >= MAX_WORKERS)
      return false;

    auto worker = std::make_unique<Worker>();
    worker->owner = args[0];
    if (owner == THREAD && name == "start" && signature == "()V")
    {
      MethodCode code;
      worker->receiver = lookup(_heap.classOf(args[0]), "run", "()V", code) ? args[0] : state[1];
      if (worker->receiver.kind == Kind::NIL)
      {
        state->bits = 1;
        return true;
      }
    }
    else if (owner == TIMER && (name == "schedule" || name == "scheduleAtFixedRate"))
    {
      const bool repeat = signature == "(Ljava/util/TimerTask;JJ)V";
      if (!repeat && (name != "schedule" || signature != "(Ljava/util/TimerTask;J)V"))
        return false;

      state = _heap.field(args[1], 0);
      const uint64_t delay_ms = longBits(args + 2);
      const uint64_t period = repeat ? longBits(args + 4) : 0;
      if (!state || state->kind != Kind::INT || state->bits || delay_ms > INT64_MAX ||
          period > INT64_MAX || (repeat && !period))
        return false;

      worker->timer = true;
      worker->receiver = args[1];
      worker->wake = _now + delay_ms;
      worker->period = period;
      worker->fixed_rate = name == "scheduleAtFixedRate";
    }
    else
    {
      return false;
    }

    _workers.push_back(std::move(worker));
    state->bits = 1;
    return true;
  }

  bool Machine::raiseException(std::string_view name)
  {
    const LoadedClass* type = resolve(name);
    return type && throwObject(createObject(*type));
  }

  bool Machine::throwObject(Slot exception)
  {
    if (exception.kind == Kind::NIL)
      return raiseException(NULL_POINTER);
    if (!instanceOf(exception, THROWABLE))
      return false;

    const auto read16 = [](const uint8_t* p) -> uint16_t
    { return (p[0] << 8) | p[1]; };
    for (uint16_t depth = _depth; depth; --depth)
    {
      Frame& frame = _frames[depth - 1];
      if (depth < _depth && frame.stream_op == StreamOp::READ_ARRAY && frame.stream_waiting && frame.stream_done &&
          instanceOf(exception, "java/io/IOException"))
      {
        for (uint16_t i = _depth; i > depth; --i)
          if (_frames[i - 1].monitor_acquired && !releaseMonitor(_frames[i - 1].monitor))
            return false;

        failInitializers(depth);
        if (_paint_depth > depth && _paint_owner == _active)
          _paint_depth = 0;

        _top = _frames[depth].base;
        _depth = depth;
        _slots[_top++] = {frame.stream_done, Kind::INT};
        frame.stream_object = {};
        frame.stream_buffer = {};
        frame.stream_op = StreamOp::NONE;
        frame.stream_waiting = false;
        frame.object_string = {};
        frame.object_pending = false;
        frame.object_ready = false;
        frame.append_pending = false;
        return true;
      }

      // ClassFile::findMethod перевірив розмір таблиці одразу після байткоду.
      const uint8_t* table = frame.code.bytes + frame.code.size;
      const uint16_t count = read16(table);
      const uint8_t* entry = table + 2;
      for (uint16_t i = 0; i < count; ++i, entry += 8)
      {
        const uint16_t start = read16(entry);
        const uint16_t end = read16(entry + 2);
        const uint16_t handler = read16(entry + 4);
        const uint16_t type = read16(entry + 6);
        if (frame.instruction < start || frame.instruction >= end)
          continue;
        if (type && !instanceOf(exception, frame.owner->className(type)))
          continue;
        if (end > frame.code.size || handler >= frame.code.size || frame.stack >= frame.limit ||
            !(frame.boundaries[handler / 8] & (1u << (handler % 8))))
          return false;

        if (_paint_depth > depth && _paint_owner == _active)
          _paint_depth = 0;

        for (uint16_t i = _depth; i > depth; --i)
          if (_frames[i - 1].monitor_acquired && !releaseMonitor(_frames[i - 1].monitor))
            return false;

        failInitializers(depth);
        _depth = depth;
        frame.image_stream = {};
        frame.image_buffer = {};
        frame.media_mime = {};
        frame.image_pending = false;
        frame.image_waiting = false;
        frame.media_pending = false;
        frame.stream_object = {};
        frame.stream_buffer = {};
        frame.stream_op = StreamOp::NONE;
        frame.stream_waiting = false;
        frame.object_string = {};
        frame.object_pending = false;
        frame.object_ready = false;
        frame.append_pending = false;
        frame.pc = handler;
        _top = frame.stack;
        _slots[_top++] = exception;
        return true;
      }
    }
    failInitializers(0);
    const LoadedClass* type = _heap.classOf(exception);
    if (type) [[unlikely]]
    {
      log_e("JME: необроблений виняток %.*s", static_cast<int>(type->name.size()), type->name.data());
      for (uint16_t depth = _depth; depth; --depth)
      {
        const Frame& frame = _frames[depth - 1];
        const auto owner = frame.owner->getName();
        log_e("JME:   у %.*s.%.*s pc=%u", static_cast<int>(owner.size()), owner.data(),
              static_cast<int>(frame.name.size()), frame.name.data(), frame.instruction);
      }
    }
    return false;
  }

  bool Machine::step(Frame& frame)
  {
    if (frame.monitor.kind != Kind::EMPTY && !frame.monitor_acquired) [[unlikely]]
    {
      if (!monitorAvailable(frame.monitor, _active))
      {
        _blocked = frame.monitor;
        _yielded = true;
        return true;
      }
      if (!acquireMonitor(frame.monitor)) [[unlikely]]
        return false;

      frame.monitor_acquired = true;
      _blocked = {};
    }

    if (frame.object_pending) [[unlikely]]
    {
      if (_top <= frame.stack || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      frame.object_hash = _slots[_top - 1].bits;
      _slots[_top - 1] = frame.object_string;
      frame.object_string = {};
      frame.object_pending = false;
      frame.object_ready = true;
      return dispatchObject(0xb7, {OBJECT_CLASS, "toString", "()Ljava/lang/String;"}, 1);
    }

    if (frame.append_pending) [[unlikely]]
    {
      if (_top - frame.stack < 2 || (_slots[_top - 1].kind != Kind::STRING && _slots[_top - 1].kind != Kind::NIL)) [[unlikely]]
        return false;

      Slot result{};
      if (!stringOp({STRING_BUFFER, "append", "(Ljava/lang/String;)Ljava/lang/StringBuffer;"}, _slots.get() + _top - 2, result)) [[unlikely]]
        return false;

      frame.append_pending = false;
      _slots[_top - 2] = result;
      --_top;
      return true;
    }

    if (frame.image_pending) [[unlikely]]
    {
      Slot& value = _slots[_top - 1];
      if (frame.image_waiting)
      {
        if (value.kind != Kind::INT) [[unlikely]]
          return false;

        const uint32_t byte = value.bits;
        frame.image_waiting = false;
        if (byte != UINT32_MAX)
        {
          if (byte > 255 || frame.image_size >= MAX_RESOURCE_BYTES)
            return raiseException("java/io/IOException");

          uint32_t capacity = 0;
          uint8_t* data = _heap.bytes(frame.image_buffer, capacity);
          if (!data) [[unlikely]]
            return false;
          if (frame.image_size == capacity)
          {
            const Slot next = allocate(std::min(capacity * 2, MAX_RESOURCE_BYTES), 8);
            if (next.kind != Kind::ARRAY || !_heap.copy(frame.image_buffer, 0, next, 0, frame.image_size)) [[unlikely]]
              return false;

            frame.image_buffer = next;
            data = _heap.bytes(next, capacity);
          }
          data[frame.image_size++] = byte;
        }

        uint32_t capacity = 0;
        uint8_t* data = _heap.bytes(frame.image_buffer, capacity);
        if (!data) [[unlikely]]
          return false;

        bool complete = byte == UINT32_MAX;
        if (!frame.media_pending && frame.image_size >= 8)
        {
          if (memcmp(data, "\x89PNG\r\n\x1a\n", 8))
            return raiseException("java/io/IOException");

          while (frame.image_size - frame.image_chunk >= 8)
          {
            const uint32_t length = big32(data + frame.image_chunk);
            if (frame.image_chunk > MAX_RESOURCE_BYTES - 12 || length > MAX_RESOURCE_BYTES - frame.image_chunk - 12)
              return raiseException("java/io/IOException");

            const uint32_t end = frame.image_chunk + length + 12;
            if (frame.image_size < end)
              break;

            const bool last = !memcmp(data + frame.image_chunk + 4, "IEND", 4);
            frame.image_chunk = end;
            if (last)
            {
              complete = true;
              break;
            }
          }
        }
        if (complete)
        {
          if (frame.media_pending)
          {
            const LoadedClass* type = resolve(BYTE_INPUT);
            if (!type) [[unlikely]]
              return false;

            const Slot input = createObject(*type);
            Slot* fields = _heap.field(input, 0);
            if (!fields) [[unlikely]]
              return false;

            fields[0] = frame.image_buffer;
            fields[1] = {0, Kind::INT};
            fields[2] = {frame.image_size, Kind::INT};
            fields[3] = {0, Kind::INT};
            _slots[_top - 2] = input;
            _slots[_top - 1] = frame.media_mime;
            frame.image_stream = {};
            frame.image_buffer = {};
            frame.media_mime = {};
            frame.image_pending = false;
            frame.media_pending = false;
            return mediaOp({MEDIA_MANAGER, "createPlayer", "(Ljava/io/InputStream;Ljava/lang/String;)Ljavax/microedition/media/Player;"}, 2);
          }

          Slot image{};
          if (!decodeImage(data, frame.image_size, image)) [[unlikely]]
            return false;

          frame.image_stream = {};
          frame.image_buffer = {};
          frame.image_pending = false;
          if (image.kind == Kind::EMPTY)
            return raiseException("java/io/IOException");

          value = image;
          return true;
        }
      }

      value = frame.image_stream;
      MethodCode code;
      const ClassFile* owner = lookup(_heap.classOf(value), "read", "()I", code);
      if (!owner || (code.access & 8)) [[unlikely]]
        return false;

      frame.image_waiting = true;
      return enter(*owner, "read", code, 1, "I");
    }

    if (frame.stream_op != StreamOp::NONE) [[unlikely]]
      return streamStep(frame);

    const uint32_t pc = frame.pc;
    if (pc >= frame.code.size) [[unlikely]]
      return false;

    const uint8_t* p = frame.code.bytes + pc;
    const bool widened = p[0] == 0xc4;
    // Межі switch уже перевірені при вході в метод; його обробник встановить pc переходу.
    const uint8_t length = widened     ? wideSize(frame.code, pc) :
        (p[0] == 0xaa || p[0] == 0xab) ? 1 :
                                         instructionSize(p[0]);
    if (!length || length > frame.code.size - pc) [[unlikely]]
      return false;
    const uint8_t op = widened ? p[1] :
        (p[0] >= OP_GETFIELD_Q && p[0] <= OP_LDC2_W_Q ? UNQUICKEN[p[0] - OP_GETFIELD_Q] : p[0]);
    const uint16_t operand = widened ? (p[2] << 8) | p[3] :
        length >= 3                  ? (p[1] << 8) | p[2] :
                                       (length == 2 ? p[1] : 0);
    frame.instruction = pc;
    frame.pc += length;
    const uint16_t available = _top - frame.stack;
    const auto push = [&](Slot value)
    {
      if (_top >= frame.limit) [[unlikely]]
        return false;

      _slots[_top++] = value;
      return true;
    };

    if (op == 0x15)
    {
      if (operand >= frame.code.max_locals || _top >= frame.limit) [[unlikely]]
        return false;

      const Slot value = _slots[frame.base + operand];
      if (value.kind != Kind::INT) [[unlikely]]
        return false;

      _slots[_top++] = value;
      return true;
    }

    const uint8_t fast_local = FAST_LOCAL_OPS[op];
    if (fast_local)
    {
      const uint16_t index = fast_local & 0x10 ? operand : fast_local & 3;
      const bool store = fast_local & 4;
      const bool reference = fast_local & 8;
      if (index >= frame.code.max_locals || (store && !available)) [[unlikely]]
        return false;

      Slot& local = _slots[frame.base + index];
      const Slot value = store ? _slots[_top - 1] : local;
      if (reference ? value.kind < Kind::NIL : value.kind != Kind::INT) [[unlikely]]
        return false;

      if (!store)
        return push(value);

      local = value;
      --_top;
      return true;
    }

    if (op == 0x2e || op == 0x33 || op == 0x4f || op == 0x54)
    {
      const bool store = op >= 0x4f;
      const uint16_t count = store ? 3 : 2;
      if (available < count || !_heap.accessFast(op, _slots.get() + _top - count)) [[unlikely]]
        return arrayOp(available, op, operand);

      _top -= store ? 3 : 1;
      return true;
    }

    if (op == 0x84)
    {
      const uint16_t index = widened ? operand : p[1];
      if (index >= frame.code.max_locals) [[unlikely]]
        return false;

      Slot& local = _slots[frame.base + index];
      if (local.kind != Kind::INT) [[unlikely]]
        return false;

      const int32_t increment = widened ? static_cast<int16_t>((p[4] << 8) | p[5]) : static_cast<int8_t>(p[2]);
      local.bits += static_cast<uint32_t>(increment);
      return true;
    }

    if (op == 0x10 || op == 0x11)
    {
      const int32_t value = op == 0x10 ? static_cast<int8_t>(operand) : static_cast<int16_t>(operand);
      return push({static_cast<uint32_t>(value), Kind::INT});
    }

    if ((op >= 0x99 && op <= 0xa4) || op == 0xa7)
    {
      const int32_t target = static_cast<int32_t>(pc) + static_cast<int16_t>(operand);
      if (target < 0 || static_cast<uint32_t>(target) >= frame.code.size ||
          !(frame.boundaries[target / 8] & (1u << (target % 8)))) [[unlikely]]
        return false;

      if (op == 0xa7)
      {
        frame.pc = target;
        return true;
      }
      const bool pair = op >= 0x9f;
      if (available < (pair ? 2 : 1)) [[unlikely]]
        return false;

      const Slot right = pair ? _slots[--_top] : Slot{0, Kind::INT};
      const Slot left = _slots[--_top];
      if (left.kind != Kind::INT || right.kind != Kind::INT) [[unlikely]]
        return false;

      if (compare(op - (pair ? 0x9f : 0x99), left.bits, right.bits))
        frame.pc = target;
      return true;
    }

    if (op == 0xb2)
    {
      const uintptr_t field_hash = (reinterpret_cast<uintptr_t>(frame.owner) >> 3) ^ operand;
      const FieldCache& cached = _field_cache[field_hash & (std::size(_field_cache) - 1)];
      if (cached.owner == frame.owner && cached.index == operand && cached.static_ready &&
          (cached.access & 8) && cached.width && _top + cached.width <= frame.limit)
      {
        const Slot* value = &cached.type->fields[cached.offset];
        if (value->kind != Kind::EMPTY)
        {
          _slots[_top] = value[0];
          if (cached.width == 2)
            _slots[_top + 1] = value[1];
          _top += cached.width;
          if (frame.resolved_pool && operand < frame.owner->poolCount())
          {
            ResolvedEntry& entry = frame.resolved_pool[operand];
            if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::FIELD_STATIC)
            {
              entry.tag = ResolvedTag::FIELD_STATIC;
              entry.target = &cached.type->fields[cached.offset];
              entry.width = cached.width;
              quickenOpcode(frame.code.bytes + pc, OP_GETSTATIC_Q);
            }
          }
          return true;
        }
      }
    }

    if (op == 0xb4 && available)
    {
      const uintptr_t field_hash = (reinterpret_cast<uintptr_t>(frame.owner) >> 3) ^ operand;
      const FieldCache& cached = _field_cache[field_hash & (std::size(_field_cache) - 1)];
      if (cached.owner == frame.owner && cached.index == operand && cached.receiver &&
          !(cached.access & 8) && cached.width && _top - 1 + cached.width <= frame.limit)
      {
        const Slot* value = _heap.cachedField(_slots[_top - 1], cached.offset, cached.receiver);
        if (value && value->kind != Kind::EMPTY)
        {
          _slots[_top - 1] = value[0];
          if (cached.width == 2)
            _slots[_top++] = value[1];
          if (frame.resolved_pool && operand < frame.owner->poolCount())
          {
            ResolvedEntry& entry = frame.resolved_pool[operand];
            if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::FIELD_INSTANCE)
            {
              entry.tag = ResolvedTag::FIELD_INSTANCE;
              entry.aux = cached.offset;
              entry.width = cached.width;
              quickenOpcode(frame.code.bytes + pc, OP_GETFIELD_Q);
            }
          }
          return true;
        }
      }
    }

    if (op == 0x60 || op == 0x64 || op == 0x68 || op == 0x78 || op == 0x7a || op == 0x7c ||
        op == 0x7e || op == 0x80 || op == 0x82)
    {
      if (available < 2 || _slots[_top - 1].kind != Kind::INT || _slots[_top - 2].kind != Kind::INT) [[unlikely]]
        return false;

      const uint32_t right = _slots[--_top].bits;
      uint32_t& left = _slots[_top - 1].bits;
      if (op == 0x60)
        left += right;
      else if (op == 0x64)
        left -= right;
      else if (op == 0x68)
        left *= right;
      else if (op == 0x78)
        left <<= right & 31;
      else if (op == 0x7a)
        left = static_cast<int32_t>(left) >> (right & 31);
      else if (op == 0x7c)
        left >>= right & 31;
      else if (op == 0x7e)
        left &= right;
      else if (op == 0x80)
        left |= right;
      else
        left ^= right;
      return true;
    }

    if (op == 0x74)
    {
      if (!available || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      _slots[_top - 1].bits = 0u - _slots[_top - 1].bits;
      return true;
    }

    if (op == 0)
      return true;
    if (op == 1)
      return push({0, Kind::NIL});
    if (op <= 8)
      return push({op - 3u, Kind::INT});
    if (op >= 0x0b && op <= 0x0d)
      return push({op == 0x0b ? 0u : op == 0x0c ? 0x3f800000u :
                                                  0x40000000u,
                   Kind::INT});
    if (op == 0x09 || op == 0x0a || op == 0x0e || op == 0x0f || op == 0x14)
    {
      if (_top + 2 > frame.limit) [[unlikely]]
        return false;

      uint32_t high = op == 0x0f ? 0x3ff00000u : 0;
      uint32_t low = op == 0x0a;
      const char type = op == 0x14 ? frame.owner->readWide(operand, high, low) : (op < 0x0e ? 'J' : 'D');
      if (!type) [[unlikely]]
        return false;

      if (op == 0x14 && frame.resolved_pool && operand < frame.owner->poolCount())
      {
        ResolvedEntry& entry = frame.resolved_pool[operand];
        if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::WIDE_CONST)
        {
          entry.tag = ResolvedTag::WIDE_CONST;
          entry.aux = high;
          entry.target = reinterpret_cast<void*>(static_cast<uintptr_t>(low));
          entry.width = type == 'J' ? 1u : 0u;
          quickenOpcode(frame.code.bytes + pc, OP_LDC2_W_Q);
        }
      }
      return push({high, type == 'J' ? Kind::LONG_HIGH : Kind::DOUBLE_HIGH}) && push({low, Kind::WIDE_LOW});
    }

    if (op == 0x12 || op == 0x13)
    {
      const uintptr_t hash = (reinterpret_cast<uintptr_t>(frame.owner) >> 3) ^ operand;
      ConstantCache& cached = _constant_cache[hash & (std::size(_constant_cache) - 1)];
      if (cached.owner == frame.owner && cached.index == operand)
      {
        if (frame.resolved_pool && operand < frame.owner->poolCount())
        {
          ResolvedEntry& entry = frame.resolved_pool[operand];
          if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::INT_CONST)
          {
            entry.tag = ResolvedTag::INT_CONST;
            entry.aux = cached.value;
            quickenOpcode(frame.code.bytes + pc, op == 0x12 ? OP_LDC_INT_Q : OP_LDC_INT_W_Q);
          }
        }
        return push({cached.value, Kind::INT});
      }

      uint32_t value;
      if (frame.owner->readInteger(operand, value) || frame.owner->readFloat(operand, value))
      {
        cached = {frame.owner, value, operand};
        if (frame.resolved_pool && operand < frame.owner->poolCount())
        {
          ResolvedEntry& entry = frame.resolved_pool[operand];
          if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::INT_CONST)
          {
            entry.tag = ResolvedTag::INT_CONST;
            entry.aux = value;
            quickenOpcode(frame.code.bytes + pc, op == 0x12 ? OP_LDC_INT_Q : OP_LDC_INT_W_Q);
          }
        }
        return push({value, Kind::INT});
      }

      const Slot ref = loadString(*frame.owner, operand);
      return ref.kind == Kind::STRING && push(ref);
    }

    if (op == 0xbc || arrayAccess(op))
      return arrayOp(available, op, operand);

    if (op == 0xc5)
    {
      const uint8_t dimensions = p[3];
      auto descriptor = frame.owner->className(operand);
      const auto type = takeType(descriptor);
      if (!dimensions || dimensions > available || !descriptor.empty() || type.size() <= dimensions ||
          type.find_first_not_of('[') < dimensions) [[unlikely]]
        return false;

      Slot* sizes = _slots.get() + _top - dimensions;
      for (uint8_t i = 0; i < dimensions; ++i)
        if (sizes[i].kind != Kind::INT || sizes[i].bits > INT32_MAX) [[unlikely]]
          return false;

      Slot root = _heap.allocateMulti(type, sizes, dimensions);
      if (root.kind == Kind::EMPTY)
      {
        // Незавершене дерево ще не потрапило до коренів GC.
        collect();
        root = _heap.allocateMulti(type, sizes, dimensions);
        if (root.kind == Kind::EMPTY) [[unlikely]]
        {
          log_e("JME: недостатньо пам'яті для %.*s, вимірів: %u", static_cast<int>(type.size()), type.data(), dimensions);
          for (uint8_t i = 0; i < dimensions; ++i)
            log_e("JME: розмір виміру %u: %u", static_cast<unsigned>(i), sizes[i].bits);
          collect();
          return raiseException("java/lang/OutOfMemoryError");
        }
      }

      sizes[0] = root;
      _top -= dimensions - 1;
      return true;
    }

    if (op >= 0x15 && op <= 0x4e)
    {
      const bool store = op >= 0x36;
      const uint8_t load = store ? op - 0x21 : op;
      if (load == 0x16 || load == 0x18 || (load >= 0x1e && load <= 0x21) || (load >= 0x26 && load <= 0x29))
      {
        const bool is_long = load == 0x16 || (load >= 0x1e && load <= 0x21);
        const uint16_t index = load < 0x1a ? operand : load - (is_long ? 0x1e : 0x26);
        if (index + 1 >= frame.code.max_locals || (store ? available < 2 : _top + 2 > frame.limit)) [[unlikely]]
          return false;

        Slot* local = _slots.get() + frame.base + index;
        Slot* stack = _slots.get() + _top - (store ? 2 : 0);
        const Slot* source = store ? stack : local;
        if (!widePair(source, is_long ? 'J' : 'D')) [[unlikely]]
          return false;

        std::copy_n(source, 2, store ? local : stack);
        _top = store ? _top - 2 : _top + 2;
        return true;
      }

      const bool reference = load == 0x19 || load >= 0x2a;
      const uint16_t index = load < 0x1a ? operand : load - (reference ? 0x2a : load >= 0x22 ? 0x22 :
                                                                                               0x1a);
      if (index >= frame.code.max_locals || (store && !available)) [[unlikely]]
        return false;

      Slot& local = _slots[frame.base + index];
      const Slot value = store ? _slots[_top - 1] : local;
      if (reference ? value.kind < Kind::NIL : value.kind != Kind::INT) [[unlikely]]
        return false;

      if (!store)
        return push(value);

      local = value;
      --_top;
      return true;
    }

    if (op == 0x57 || op == 0x58)
    {
      const uint16_t count = op == 0x57 ? 1 : 2;
      if (available < count || _slots[_top - count].kind == Kind::WIDE_LOW) [[unlikely]]
        return false;

      _top -= count;
      return true;
    }

    if (op >= 0x59 && op <= 0x5e)
    {
      if (op == 0x59 || op == 0x5c)
      {
        const uint16_t count = op == 0x59 ? 1 : 2;
        if (available < count || _top + count > frame.limit || _slots[_top - count].kind == Kind::WIDE_LOW) [[unlikely]]
          return false;

        _slots[_top] = _slots[_top - count];
        if (count == 2)
          _slots[_top + 1] = _slots[_top - 1];
        _top += count;
        return true;
      }

      const uint16_t copies = op < 0x5c ? 1 : 2;
      const uint16_t below = (op - 0x59) % 3;
      if (available < copies + below || _top + copies > frame.limit) [[unlikely]]
        return false;

      Slot* end = _slots.get() + _top;
      Slot* start = end - copies - below;
      if (start->kind == Kind::WIDE_LOW || end[-copies].kind == Kind::WIDE_LOW) [[unlikely]]
        return false;

      std::copy(end - copies, end, end);
      std::rotate(start, end, end + copies);
      _top += copies;
      return true;
    }

    if (op == 0x5f)
    {
      if (available < 2 || _slots[_top - 1].kind == Kind::WIDE_LOW || _slots[_top - 2].kind == Kind::WIDE_LOW) [[unlikely]]
        return false;

      std::swap(_slots[_top - 1], _slots[_top - 2]);
      return true;
    }

    if (op == 0x85)
    {
      if (!available || _top == frame.limit || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      setLong(_slots.get() + _top - 1, static_cast<int32_t>(_slots[_top - 1].bits));
      ++_top;
      return true;
    }

    if (op == 0x86)
    {
      if (!available || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      const float value = static_cast<float>(static_cast<int32_t>(_slots[_top - 1].bits));
      std::memcpy(&_slots[_top - 1].bits, &value, sizeof(value));
      return true;
    }

    if (op == 0x8b)
    {
      if (!available || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      float value;
      std::memcpy(&value, &_slots[_top - 1].bits, sizeof(value));
      int32_t result = 0;
      if (std::isnan(value))
        result = 0;
      else if (value >= 2147483648.0f)
        result = INT32_MAX;
      else if (value <= -2147483648.0f)
        result = INT32_MIN;
      else
        result = static_cast<int32_t>(value);
      _slots[_top - 1].bits = static_cast<uint32_t>(result);
      return true;
    }

    if (op == 0x62 || op == 0x66 || op == 0x6a || op == 0x6e || op == 0x72 || op == 0x76 ||
        op == 0x95 || op == 0x96)
    {
      const uint16_t count = op == 0x76 ? 1 : 2;
      if (available < count || _slots[_top - count].kind != Kind::INT || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      Slot* left = &_slots[_top - count];
      if (op == 0x76)
      {
        left->bits ^= 0x80000000u;
        return true;
      }
      float a;
      float b;
      std::memcpy(&a, &left->bits, sizeof(a));
      std::memcpy(&b, &_slots[_top - 1].bits, sizeof(b));
      --_top;
      if (op == 0x95 || op == 0x96)
      {
        const int32_t result = std::isnan(a) || std::isnan(b) ? (op == 0x95 ? -1 : 1) : (a > b) - (a < b);
        left->bits = static_cast<uint32_t>(result);
        return true;
      }
      float result;
      switch (op)
      {
        case 0x62:
          result = a + b;
          break;
        case 0x66:
          result = a - b;
          break;
        case 0x6a:
          result = a * b;
          break;
        case 0x6e:
          result = a / b;
          break;
        default:
          result = fmodf(a, b);
          break;
      }
      std::memcpy(&left->bits, &result, sizeof(result));
      return true;
    }

    if (op == 0x87)
    {
      if (!available || _top == frame.limit || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      const uint32_t input = _slots[_top - 1].bits;
      const bool negative = (input & 0x80000000u) != 0;
      const uint32_t magnitude = negative ? 0u - input : input;
      uint32_t high = 0;
      uint32_t low = 0;
      if (magnitude)
      {
        uint32_t power = 0;
        for (uint32_t value = magnitude; value > 1; value >>= 1)
          ++power;

        const uint64_t fraction = (static_cast<uint64_t>(magnitude) << (52 - power)) & 0xfffffffffffffULL;
        high = (negative ? 0x80000000u : 0) | ((power + 1023) << 20) | static_cast<uint32_t>(fraction >> 32);
        low = static_cast<uint32_t>(fraction);
      }
      _slots[_top - 1] = {high, Kind::DOUBLE_HIGH};
      _slots[_top++] = {low, Kind::WIDE_LOW};
      return true;
    }

    if (op == 0x8e)
    {
      if (available < 2 || !widePair(_slots.get() + _top - 2, 'D')) [[unlikely]]
        return false;

      const uint32_t high = _slots[_top - 2].bits;
      const uint32_t low = _slots[_top - 1].bits;
      const bool negative = (high & 0x80000000u) != 0;
      const uint32_t exponent = (high >> 20) & 0x7ffu;
      uint32_t result = 0;
      if (exponent == 0x7ffu && ((high & 0xfffffu) || low))
        result = 0;
      else if (exponent >= 1023 + 31)
        result = negative ? 0x80000000u : 0x7fffffffu;
      else if (exponent >= 1023)
      {
        const uint64_t fraction = (static_cast<uint64_t>((high & 0xfffffu) | 0x100000u) << 32) | low;
        const uint32_t magnitude = static_cast<uint32_t>(fraction >> (52 - (exponent - 1023)));
        result = negative ? 0u - magnitude : magnitude;
      }
      _slots[_top - 2] = {result, Kind::INT};
      --_top;
      return true;
    }

    if (op == 0x88 || op == 0x94 || (op >= 0x61 && op <= 0x83 && (op & 1)))
    {
      const bool shift = op >= 0x79 && op <= 0x7d;
      const uint16_t count = op == 0x75 || op == 0x88 ? 2 : (shift ? 3 : 4);
      if (available < count) [[unlikely]]
        return false;

      Slot* args = _slots.get() + _top - count;
      if (!widePair(args, 'J') || (shift && args[2].kind != Kind::INT) || (count == 4 && !widePair(args + 2, 'J'))) [[unlikely]]
        return false;

      uint64_t left = longBits(args);
      const uint64_t right = count == 4 ? longBits(args + 2) : 0;
      const int64_t a = static_cast<int64_t>(left);
      const int64_t b = static_cast<int64_t>(right);
      switch (op)
      {
        case 0x61:
          left += right;
          break;
        case 0x65:
          left -= right;
          break;
        case 0x69:
          left *= right;
          break;
        case 0x6d:
        case 0x71:
          if (!b) [[unlikely]]
            return false;

          if (a == INT64_MIN && b == -1)
            left = op == 0x6d ? left : 0;
          else
            left = op == 0x6d ? a / b : a % b;
          break;
        case 0x75:
          left = 0 - left;
          break;
        case 0x79:
          left <<= args[2].bits & 63;
          break;
        case 0x7b:
          left = a >> (args[2].bits & 63);
          break;
        case 0x7d:
          left >>= args[2].bits & 63;
          break;
        case 0x7f:
          left &= right;
          break;
        case 0x81:
          left |= right;
          break;
        case 0x83:
          left ^= right;
          break;
        case 0x88:
        case 0x94:
          args[0] = {op == 0x88 ? args[1].bits : static_cast<uint32_t>((a > b) - (a < b)), Kind::INT};
          _top -= count - 1;
          return true;
        default:
          return false;
      }
      setLong(args, left);
      _top -= count - 2;
      return true;
    }

    if (op >= 0x60 && op <= 0x82)
    {
      if (!available || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      if (op == 0x74)
      {
        _slots[_top - 1].bits = 0u - _slots[_top - 1].bits;
        return true;
      }

      if (available < 2 || _slots[_top - 2].kind != Kind::INT) [[unlikely]]
        return false;

      --_top;
      return arithmetic(op, _slots[_top - 1].bits, _slots[_top].bits);
    }

    if (op >= 0x91 && op <= 0x93)
    {
      if (!available || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      Slot& value = _slots[_top - 1];
      value.bits = narrowInteger(value.bits, "BCS"[op - 0x91]);
      return true;
    }

    if (op == 0xaa || op == 0xab)
    {
      if (!available || _slots[_top - 1].kind != Kind::INT) [[unlikely]]
        return false;

      const uint32_t key = _slots[--_top].bits;
      const uint8_t* table = frame.code.bytes + ((pc + 4u) & ~3u);
      uint32_t offset = big32(table);
      if (op == 0xaa)
      {
        const uint32_t low = big32(table + 4);
        if (key - low <= big32(table + 8) - low)
          offset = big32(table + 12 + (key - low) * 4);
      }
      else
      {
        uint32_t first = 0;
        uint32_t end = big32(table + 4);
        while (first < end)
        {
          const uint32_t mid = (first + end) / 2;
          const uint8_t* pair = table + 8 + mid * 8;
          const uint32_t match = big32(pair);
          if (match == key)
          {
            offset = big32(pair + 4);
            break;
          }

          if (static_cast<int32_t>(match) < static_cast<int32_t>(key))
            first = mid + 1;
          else
            end = mid;
        }
      }

      frame.pc = pc + offset;
      return frame.pc < frame.code.size && (frame.boundaries[frame.pc / 8] & (1u << (frame.pc % 8)));
    }

    if ((op >= 0x99 && op <= 0xa7) || op == 0xc6 || op == 0xc7)
    {
      const int32_t target = static_cast<int32_t>(pc) + static_cast<int16_t>(operand);
      if (target < 0 || static_cast<uint32_t>(target) >= frame.code.size ||
          !(frame.boundaries[target / 8] & (1u << (target % 8)))) [[unlikely]]
        return false;

      bool jump = true;
      if (op != 0xa7)
      {
        const bool pair = op >= 0x9f && op <= 0xa6;
        if (available < (pair ? 2 : 1)) [[unlikely]]
          return false;

        const Slot right = pair ? _slots[--_top] : Slot{0, op >= 0xc6 ? Kind::NIL : Kind::INT};
        const Slot left = _slots[--_top];
        if (op >= 0xa5)
        {
          if (left.kind < Kind::NIL || right.kind < Kind::NIL) [[unlikely]]
            return false;

          const bool same = left.kind == right.kind && left.bits == right.bits;
          jump = same == (op == 0xa5 || op == 0xc6);
        }
        else
        {
          if (left.kind != Kind::INT || right.kind != Kind::INT) [[unlikely]]
            return false;

          jump = compare(op - (pair ? 0x9f : 0x99), left.bits, right.bits);
        }
      }

      if (jump)
        frame.pc = target;
      return true;
    }

    if (op == 0xad || op == 0xaf)
    {
      const char type = op == 0xad ? 'J' : 'D';
      if (_depth < 2 || available < 2 || frame.base + 2 > _frames[_depth - 2].limit ||
          frame.result.size() != 1 || frame.result.front() != type || !widePair(_slots.get() + _top - 2, type)) [[unlikely]]
        return false;
      if (frame.monitor_acquired && !releaseMonitor(frame.monitor)) [[unlikely]]
        return false;

      _slots[frame.base] = _slots[_top - 2];
      _slots[frame.base + 1] = _slots[_top - 1];
      _top = frame.base + 2;
      --_depth;
      return true;
    }

    if (op == 0xac || op == 0xae || op == 0xb0 || op == 0xb1)
    {
      if ((frame.result == "V") != (op == 0xb1)) [[unlikely]]
        return false;

      Slot result{};
      if (op != 0xb1)
      {
        if (_depth < 2 || !available || frame.base >= _frames[_depth - 2].limit) [[unlikely]]
          return false;

        result = _slots[_top - 1];
        if ((op == 0xac || op == 0xae) != (result.kind == Kind::INT) ||
            (op == 0xae ? frame.result != "F" : op == 0xac && frame.result == "F") ||
            !accepts(result, frame.result)) [[unlikely]]
          return false;

        if (op == 0xac)
          result.bits = narrowInteger(result.bits, frame.result.front());
      }

      if (frame.monitor_acquired && !releaseMonitor(frame.monitor)) [[unlikely]]
        return false;

      if (frame.is_clinit) [[unlikely]]
        for (auto& type : _classes)
          if (type->source == frame.owner && type->initializing && type->init_owner == _active)
          {
            type->initialized = true;
            type->initializing = false;
            type->init_owner = nullptr;
            break;
          }

      _top = frame.base;
      if (_depth == _paint_depth && _paint_owner == _active)
      {
#if JME_DIAGNOSTICS_ENABLED
        _diagnostics.finishPaint();
#endif
        if (!drawCommands()) [[unlikely]]
          return false;

        _paint_depth = 0;
        _status = Status::FRAME_READY;
      }
      --_depth;
      if (op != 0xb1)
        _slots[_top++] = result;
      return true;
    }

    if (op == 0xc2 || op == 0xc3)
    {
      if (!available) [[unlikely]]
        return false;

      const Slot object = _slots[_top - 1];
      if (object.kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (object.kind < Kind::OBJECT) [[unlikely]]
        return false;

      if (op == 0xc2)
      {
        if (!monitorAvailable(object, _active))
        {
          _blocked = object;
          _yielded = true;
          frame.pc = pc;
          return true;
        }
        if (!acquireMonitor(object)) [[unlikely]]
          return false;

        _blocked = {};
      }
      else
      {
        if (!releaseMonitor(object))
          return raiseException("java/lang/IllegalMonitorStateException");
      }
      --_top;
      return true;
    }

    if (op == 0xbf)
      return available && throwObject(_slots[_top - 1]);

    if (op == 0xbd || op == 0xc0 || op == 0xc1)
    {
      const auto name = frame.owner->className(operand);
      if (!available || name.empty()) [[unlikely]]
        return false;

      Slot& value = _slots[_top - 1];
      if (op == 0xbd)
      {
        if (value.kind != Kind::INT) [[unlikely]]
          return false;
        if (value.bits > INT32_MAX)
          return raiseException("java/lang/NegativeArraySizeException");

        Slot ref = _heap.allocateSlots(nullptr, name, value.bits);
        if (ref.kind == Kind::EMPTY)
        {
          collect();
          ref = _heap.allocateSlots(nullptr, name, value.bits);
          if (ref.kind == Kind::EMPTY) [[unlikely]]
          {
            log_e("JME: не вдалося створити масив посилань %.*s, довжина=%u",
                  static_cast<int>(name.size()), name.data(), value.bits);
            _heap.logAllocationFailure(value.bits, sizeof(Slot));
            return raiseException("java/lang/OutOfMemoryError");
          }
        }

        value = ref;
        return true;
      }
      if (value.kind < Kind::NIL) [[unlikely]]
        return false;

      const bool matches = instanceOf(value, name);
      if (matches && value.kind == Kind::OBJECT && frame.resolved_pool && operand < frame.owner->poolCount())
      {
        const LoadedClass* rcls = _heap.classOf(value);
        if (rcls)
        {
          ResolvedEntry& entry = frame.resolved_pool[operand];
          if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::TYPE_CHECK || entry.tag == ResolvedTag::NEW_CLASS)
          {
            if (entry.tag == ResolvedTag::NONE)
              entry.tag = ResolvedTag::TYPE_CHECK;
            entry.cached_class = rcls;
            quickenOpcode(frame.code.bytes + pc, op == 0xc0 ? OP_CHECKCAST_Q : OP_INSTANCEOF_Q);
          }
        }
      }
      if (op == 0xc0)
        return matches || value.kind == Kind::NIL;

      value = {matches, Kind::INT};
      return true;
    }

    if ((op >= 0xb2 && op <= 0xb9) || op == 0xbb)
    {
      const bool field = op <= 0xb5;
      const uintptr_t hash = (reinterpret_cast<uintptr_t>(frame.owner) >> 3) ^ operand ^ (static_cast<uintptr_t>(op) << 4);
      MemberCache& cached = _member_cache[hash & (std::size(_member_cache) - 1)];
      MemberRef member;
      LoadedClass* resolved = nullptr;
      if (cached.owner == frame.owner && cached.index == operand && cached.opcode == op)
      {
        member = cached.member;
        resolved = cached.resolved;
      }
      else
      {
        member = op == 0xbb ? MemberRef{frame.owner->className(operand), {}, {}} : frame.owner->memberRef(operand, op);
        cached = {frame.owner, nullptr, member, operand, op};
      }
#if JME_DIAGNOSTICS_ENABLED
      if (_paint_depth && _paint_owner == _active && op >= 0xb6 && op <= 0xb9 &&
          (member.owner == GRAPHICS || member.owner == DIRECT_GRAPHICS || member.owner == FONT || member.owner == DIRECT_UTILS))
        ++_diagnostics.paint_graphics_calls;
#endif
      const auto name = member.owner;
      if (name.empty()) [[unlikely]]
        return false;

      if (op == 0xb2 && name == SYSTEM_CLASS && member.descriptor == "Ljava/io/PrintStream;" &&
          (member.name == "out" || member.name == "err"))
        return push({member.name == "out" ? 1u : 2u, Kind::DEVICE});

      if (op == 0xbb && name == STRING_CLASS)
      {
        const Slot ref = allocate(0);
        return ref.kind == Kind::STRING && push(ref);
      }

      const bool active_use = op == 0xbb || op == 0xb2 || op == 0xb3 || op == 0xb8;
      LoadedClass* target = resolved;
      if (active_use && (!target || !target->initialized) &&
          name != DISPLAY_CLASS && name != SYSTEM_CLASS && name != MEDIA_MANAGER && name != IMAGE_CLASS &&
          name != MATH && name != FONT && name != "java/lang/Class" && name != DIRECT_UTILS && name != DEVICE_CONTROL &&
          name != "javax/microedition/io/Connector")
      {
        if (!target)
        {
          target = resolve(name);
          if (!target) [[unlikely]]
          {
            log_e("JME: не вдалося підготувати клас %.*s", static_cast<int>(name.size()), name.data());
            return false;
          }
        }
        const InitResult init = initialize(*target);
        if (init == InitResult::ERROR) [[unlikely]]
          return false;
        if (init == InitResult::THROWN)
          return true;
        if (init == InitResult::PENDING)
        {
          frame.pc = pc;
          return true;
        }
        if (target->initialized && cached.owner == frame.owner && cached.index == operand && cached.opcode == op)
          cached.resolved = target;
      }

      if (field)
      {
        const bool success = accessField(frame, op, member, operand);
        const uintptr_t field_hash = (reinterpret_cast<uintptr_t>(frame.owner) >> 3) ^ operand;
        FieldCache& field_cached = _field_cache[field_hash & (std::size(_field_cache) - 1)];
        if (success && target && target->initialized && field_cached.type && field_cached.type->initialized &&
            field_cached.owner == frame.owner && field_cached.index == operand)
          field_cached.static_ready = true;
        if (success && frame.resolved_pool && operand < frame.owner->poolCount() &&
            field_cached.owner == frame.owner && field_cached.index == operand)
        {
          ResolvedEntry& entry = frame.resolved_pool[operand];
          const char fch = member.descriptor.front();
          const uint16_t narrow_char = (fch == 'B' || fch == 'S' || fch == 'C' || fch == 'Z') ? static_cast<uint16_t>(fch) : 0u;
          if ((op == 0xb4 || (op == 0xb5 && !(field_cached.access & 0x10))) &&
              (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::FIELD_INSTANCE))
          {
            entry.tag = ResolvedTag::FIELD_INSTANCE;
            entry.aux = field_cached.offset;
            entry.width = field_cached.width;
            entry.extra = narrow_char;
            quickenOpcode(frame.code.bytes + pc, op == 0xb4 ? OP_GETFIELD_Q : OP_PUTFIELD_Q);
          }
          else if ((op == 0xb2 || (op == 0xb3 && !(field_cached.access & 0x10))) && field_cached.static_ready &&
                   (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::FIELD_STATIC))
          {
            entry.tag = ResolvedTag::FIELD_STATIC;
            entry.target = &field_cached.type->fields[field_cached.offset];
            entry.width = field_cached.width;
            entry.extra = narrow_char;
            quickenOpcode(frame.code.bytes + pc, op == 0xb2 ? OP_GETSTATIC_Q : OP_PUTSTATIC_Q);
          }
        }
        return success;
      }
      if (op != 0xbb)
      {
        const uint16_t prev_depth = _depth;
        const Slot stream_receiver = op == 0xb6 && _top > frame.stack &&
                (name == DATA_INPUT || name == INPUT_STREAM || name == BYTE_INPUT ||
                 ((member.name == "getWidth" || member.name == "getHeight") && member.descriptor == "()I")) ?
            _slots[_top - 1] :
            Slot{};
        bool result = false;
#if JME_DIAGNOSTICS_ENABLED
        const bool graphics_call = name == GRAPHICS || name == DIRECT_GRAPHICS || name == FONT ||
                                   name == DIRECT_UTILS || name == IMAGE_CLASS ||
                                   (name == GAME_CANVAS && member.name == "flushGraphics");
        if (graphics_call)
        {
          const uint32_t graphics_started = diagnosticMicros();
          result = invoke(frame, op, member, target);
          _diagnostics.graphics_us += static_cast<uint32_t>(diagnosticMicros()) - graphics_started;
          ++_diagnostics.graphics_calls;
        }
        else
#endif
        {
          result = invoke(frame, op, member, target);
        }
        if (result && _depth == prev_depth && frame.resolved_pool && operand < frame.owner->poolCount() &&
            !frame.append_pending && !frame.image_pending && !frame.object_pending && frame.stream_op == StreamOp::NONE)
        {
          if (op == 0xb6 && name == GRAPHICS)
          {
            const GraphicsOp gop = classifyGraphicsOp(member);
            if (gop != GraphicsOp::NONE)
            {
              ResolvedEntry& entry = frame.resolved_pool[operand];
              if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::GRAPHICS_OP)
              {
                entry.tag = ResolvedTag::GRAPHICS_OP;
                entry.extra = static_cast<uint16_t>(gop);
                quickenOpcode(frame.code.bytes + pc, OP_GRAPHICS_Q);
              }
            }
          }
          else if (op == 0xb6)
          {
            NativeQuickOp nop = NativeQuickOp::NONE;
            const LoadedClass* expected_cls = nullptr;
            if (name == VECTOR)
            {
              if (member.name == "elementAt" && member.descriptor == "(I)Ljava/lang/Object;")
                nop = NativeQuickOp::VECTOR_ELEMENT_AT;
              else if (member.name == "size" && member.descriptor == "()I")
                nop = NativeQuickOp::VECTOR_SIZE;
              else if (member.name == "isEmpty" && member.descriptor == "()Z")
                nop = NativeQuickOp::VECTOR_IS_EMPTY;

              if (nop != NativeQuickOp::NONE)
                expected_cls = resolve(VECTOR);
            }
            else if (name == IMAGE_CLASS)
            {
              if (member.name == "getWidth" && member.descriptor == "()I")
                nop = NativeQuickOp::IMAGE_GET_WIDTH;
              else if (member.name == "getHeight" && member.descriptor == "()I")
                nop = NativeQuickOp::IMAGE_GET_HEIGHT;
            }
            else if (name == STRING_CLASS)
            {
              if (member.name == "length" && member.descriptor == "()I")
                nop = NativeQuickOp::STRING_LENGTH;
              else if (member.name == "charAt" && member.descriptor == "(I)C")
                nop = NativeQuickOp::STRING_CHAR_AT;
            }
            else if (name == RANDOM)
            {
              if (member.name == "nextInt" && member.descriptor == "()I")
                nop = NativeQuickOp::RANDOM_NEXT_INT_0;
              else if (member.name == "nextInt" && member.descriptor == "(I)I")
                nop = NativeQuickOp::RANDOM_NEXT_INT_1;

              if (nop != NativeQuickOp::NONE)
                expected_cls = resolve(RANDOM);
            }
            else if (name == DATA_INPUT && stream_receiver.kind == Kind::OBJECT)
            {
              if (member.name == "readByte" && member.descriptor == "()B")
                nop = NativeQuickOp::DATA_READ_BYTE;
              else if (member.name == "readUnsignedByte" && member.descriptor == "()I")
                nop = NativeQuickOp::DATA_READ_UBYTE;
              else if (member.name == "readBoolean" && member.descriptor == "()Z")
                nop = NativeQuickOp::DATA_READ_BOOL;
              else if (member.name == "readShort" && member.descriptor == "()S")
                nop = NativeQuickOp::DATA_READ_SHORT;
              else if (member.name == "readUnsignedShort" && member.descriptor == "()I")
                nop = NativeQuickOp::DATA_READ_USHORT;
              else if (member.name == "readChar" && member.descriptor == "()C")
                nop = NativeQuickOp::DATA_READ_CHAR;
              else if (member.name == "readInt" && member.descriptor == "()I")
                nop = NativeQuickOp::DATA_READ_INT;
              else if (member.name == "read" && member.descriptor == "()I")
                nop = NativeQuickOp::DATA_READ_1;

              if (nop != NativeQuickOp::NONE)
              {
                const LoadedClass* dis_cls = _heap.classOf(stream_receiver);
                const Slot* df = dis_cls && dis_cls->name == DATA_INPUT ? _heap.field(stream_receiver, 0) : nullptr;
                const LoadedClass* inner_cls = df && df[0].kind == Kind::OBJECT ? _heap.classOf(df[0]) : nullptr;
                if (inner_cls && (inner_cls->name == INPUT_STREAM || inner_cls->name == BYTE_INPUT))
                {
                  ResolvedEntry& entry = frame.resolved_pool[operand];
                  if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::NATIVE_OP)
                  {
                    entry.tag = ResolvedTag::NATIVE_OP;
                    entry.cached_class = dis_cls;
                    entry.target = const_cast<LoadedClass*>(inner_cls);
                    entry.width = inner_cls->name == BYTE_INPUT ? 1u : 0u;
                    entry.extra = static_cast<uint16_t>(nop);
                    quickenOpcode(frame.code.bytes + pc, OP_NATIVE_VIRTUAL_Q);
                  }
                }
                nop = NativeQuickOp::NONE;
              }
            }
            else if ((name == INPUT_STREAM || name == BYTE_INPUT) && stream_receiver.kind == Kind::OBJECT &&
                     member.name == "read" && member.descriptor == "()I")
            {
              const LoadedClass* cls = _heap.classOf(stream_receiver);
              if (cls && (cls->name == INPUT_STREAM || cls->name == BYTE_INPUT))
              {
                ResolvedEntry& entry = frame.resolved_pool[operand];
                if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::NATIVE_OP)
                {
                  entry.tag = ResolvedTag::NATIVE_OP;
                  entry.cached_class = cls;
                  entry.width = cls->name == BYTE_INPUT ? 1u : 0u;
                  entry.extra = static_cast<uint16_t>(NativeQuickOp::STREAM_READ_1);
                  quickenOpcode(frame.code.bytes + pc, OP_NATIVE_VIRTUAL_Q);
                }
              }
            }
            else if ((member.name == "getWidth" || member.name == "getHeight") && member.descriptor == "()I" &&
                     stream_receiver.kind == Kind::OBJECT && instanceOf(stream_receiver, CANVAS))
            {
              const LoadedClass* cls = _heap.classOf(stream_receiver);
              if (cls)
              {
                ResolvedEntry& entry = frame.resolved_pool[operand];
                if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::NATIVE_OP)
                {
                  entry.tag = ResolvedTag::NATIVE_OP;
                  entry.cached_class = cls;
                  entry.width = instanceOf(stream_receiver, FULL_CANVAS) ? 0u :
                      (instanceOf(stream_receiver, GAME_CANVAS) ? 2u : 1u);
                  entry.extra = static_cast<uint16_t>(member.name == "getWidth" ? NativeQuickOp::CANVAS_GET_WIDTH : NativeQuickOp::CANVAS_GET_HEIGHT);
                  quickenOpcode(frame.code.bytes + pc, OP_NATIVE_VIRTUAL_Q);
                }
              }
            }
            if (nop != NativeQuickOp::NONE && ((name != VECTOR && name != RANDOM) || expected_cls))
            {
              ResolvedEntry& entry = frame.resolved_pool[operand];
              if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::NATIVE_OP)
              {
                entry.tag = ResolvedTag::NATIVE_OP;
                entry.cached_class = expected_cls;
                entry.extra = static_cast<uint16_t>(nop);
                quickenOpcode(frame.code.bytes + pc, OP_NATIVE_VIRTUAL_Q);
              }
            }
          }
          else if (op == 0xb8 && (name == MATH || name == THREAD))
          {
            NativeQuickOp nop = NativeQuickOp::NONE;
            if (name == MATH)
            {
              if (member.name == "abs" && member.descriptor == "(I)I")
                nop = NativeQuickOp::MATH_ABS_I;
              else if (member.name == "min" && member.descriptor == "(II)I")
                nop = NativeQuickOp::MATH_MIN_I;
              else if (member.name == "max" && member.descriptor == "(II)I")
                nop = NativeQuickOp::MATH_MAX_I;
            }
            else if (member.name == "yield" && member.descriptor == "()V")
            {
              nop = NativeQuickOp::THREAD_YIELD;
            }

            if (nop != NativeQuickOp::NONE)
            {
              ResolvedEntry& entry = frame.resolved_pool[operand];
              if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::NATIVE_OP)
              {
                entry.tag = ResolvedTag::NATIVE_OP;
                entry.extra = static_cast<uint16_t>(nop);
                quickenOpcode(frame.code.bytes + pc, OP_NATIVE_STATIC_Q);
              }
            }
          }
        }
        if (result && _depth == prev_depth + 1 && frame.resolved_pool && operand < frame.owner->poolCount() &&
            !frame.append_pending && !frame.image_pending && !frame.object_pending && frame.stream_op == StreamOp::NONE &&
            (op == 0xb6 || op == 0xb7 || (op == 0xb8 && target && target->initialized)))
        {
          const Frame& callee = _frames[prev_depth];
          if (!(callee.code.access & 0x20) && callee.code.bytes && callee.name == member.name)
          {
            const MethodInfo* info = getMethodInfo(*callee.owner, callee.name, callee.code, callee.args, callee.result);
            if (info)
            {
              ResolvedEntry& entry = frame.resolved_pool[operand];
              if ((op == 0xb8 || op == 0xb7) && (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::DIRECT_METHOD))
              {
                entry.tag = ResolvedTag::DIRECT_METHOD;
                entry.target = const_cast<MethodInfo*>(info);
                quickenOpcode(frame.code.bytes + pc, op == 0xb8 ? OP_INVOKESTATIC_Q : OP_INVOKESPECIAL_Q);
              }
              else if (op == 0xb6 && (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::VIRTUAL_METHOD))
              {
                const LoadedClass* rcls = _heap.classOf(_slots[callee.base]);
                if (rcls)
                {
                  entry.tag = ResolvedTag::VIRTUAL_METHOD;
                  entry.target = const_cast<MethodInfo*>(info);
                  entry.cached_class = rcls;
                  quickenOpcode(frame.code.bytes + pc, OP_INVOKEVIRTUAL_Q);
                }
              }
            }
          }
        }
        return result;
      }
      if (!target) [[unlikely]]
        return false;

      const Slot ref = createObject(*target);
      if (ref.kind != Kind::OBJECT && target->source && !target->source->isConcrete()) [[unlikely]]
        log_e("JME: неможливо створити екземпляр абстрактного класу %.*s", static_cast<int>(name.size()), name.data());
      if (ref.kind != Kind::OBJECT) [[unlikely]]
        return false;
      if (!push(ref)) [[unlikely]]
      {
        log_e("JME: недостатньо місця на стеку для нового об'єкта %.*s", static_cast<int>(name.size()), name.data());
        return false;
      }
      if (target->initialized && frame.resolved_pool && operand < frame.owner->poolCount())
      {
        ResolvedEntry& entry = frame.resolved_pool[operand];
        if (entry.tag == ResolvedTag::NONE || entry.tag == ResolvedTag::NEW_CLASS)
        {
          entry.tag = ResolvedTag::NEW_CLASS;
          entry.target = target;
          quickenOpcode(frame.code.bytes + pc, OP_NEW_Q);
        }
      }
      return true;
    }

    return false;
  }

  static bool resourcePath(std::u16string_view name, std::string_view owner, String& path)
  {
    if (!name.empty() && name.front() == '/')
    {
      name.remove_prefix(1);
    }
    else
    {
      const size_t slash = owner.rfind('/');
      if (slash != owner.npos && !path.concat(owner.data(), slash + 1))
        return false;
    }

    if (name.empty() || !path.reserve(path.length() + name.size()))
      return false;

    for (size_t i = 0; i < name.size(); ++i)
    {
      uint32_t code = name[i];
      if (!code || (code >= 0xdc00 && code <= 0xdfff))
        return false;

      if (code >= 0xd800 && code <= 0xdbff)
      {
        if (++i == name.size() || name[i] < 0xdc00 || name[i] > 0xdfff)
          return false;

        code = 0x10000 + ((code - 0xd800) << 10) + (name[i] - 0xdc00);
      }

      const unsigned size = code < 0x80 ? 1 : (code < 0x800 ? 2 : (code < 0x10000 ? 3 : 4));
      char bytes[4];
      for (unsigned j = size - 1; j; --j)
      {
        bytes[j] = 0x80 | (code & 0x3f);
        code >>= 6;
      }
      bytes[0] = code | (size == 1 ? 0 : (size == 2 ? 0xc0 : (size == 3 ? 0xe0 : 0xf0)));
      if (!path.concat(bytes, size))
        return false;
    }

    return true;
  }

  Slot Machine::createImage(uint16_t width, uint16_t height, bool writable, bool opaque)
  {
    Slot ref = _heap.allocateImage(width, height, writable, opaque);
    if (ref.kind == Kind::EMPTY)
    {
      collect();
      ref = _heap.allocateImage(width, height, writable, opaque);
      if (ref.kind == Kind::EMPTY && width && height) [[unlikely]]
      {
        log_e("JME: не вдалося виділити зображення %ux%u", static_cast<unsigned>(width), static_cast<unsigned>(height));
        _heap.logAllocationFailure(static_cast<uint32_t>(width) * height, sizeof(uint16_t));
      }
    }
    return ref;
  }

  bool Machine::decodeImage(uint8_t* data, uint32_t size, Slot& image)
  {
    if (size < 33 || memcmp(data, "\x89PNG\r\n\x1a\n", 8))
      return true;

    const uint32_t width = big32(data + 16);
    const uint32_t height = big32(data + 20);
    if (!width || !height || width > UINT16_MAX || height > UINT16_MAX)
      return true;

    const Slot ref = createImage(width, height, false);
    if (ref.kind == Kind::EMPTY)
      return false;

    if (PngLoader::decodeMemory(data, size, _heap.image(ref).pixels, width, height))
      image = ref;

    return true;
  }

  bool Machine::loadImage(Slot& value)
  {
    String path;
    if (!resourcePath(_heap.stringValue(value), {}, path))
      return false;

    Resource png = _jar.read(path.c_str(), MAX_RESOURCE_BYTES);
    if (!png.data)
    {
      log_i("JME: ресурс %s недоступний", path.c_str());
      return raiseException("java/io/IOException");
    }

    Slot ref{};
    if (!decodeImage(png.data.get(), png.size, ref))
      return false;

    if (ref.kind == Kind::EMPTY) [[unlikely]]
    {
      log_e("JME: не вдалося декодувати PNG %s", path.c_str());
      return raiseException("java/io/IOException");
    }

    value = ref;
    return true;
  }

  bool Machine::prepareSynth()
  {
    if (!_volume || _stage == Stage::STOP)
      return false;

    if (!_synth)
    {
      _synth = std::make_unique<SynthGenerator>();
      if (!_synth->init(32000, 0)) [[unlikely]]
      {
        log_e("JME: аудіо недоступне, продовжуємо без звуку");
        _synth.reset();
        _volume = 0;
        return false;
      }

      _synth->setWaveType(WaveType::SINE);
      _synth->setAttack(0.0f);
      _synth->setSustain(1.0f);
      _synth->setRelease(0.02f);
    }
    return true;
  }

  bool Machine::playTone(int32_t note, int32_t duration, int32_t volume)
  {
    if (note < 0 || note > 127 || duration <= 0)
      return false;

    if (_tone_duration)
    {
      _synth->stopAllSound();
      _tone_duration = 0;
    }
    if (volume <= 0 || !prepareSynth())
      return true;

    stopMidi("stopped");
    _synth->setSynthLevel(std::min<int32_t>(volume, 100) * 0.01f);
    _synth->setMasterVolume(_volume * 0.01f);
    _synth->noteOnMidi(note);
    _tone_start = millis();
    _tone_duration = duration;
    return true;
  }

  bool Machine::streamStep(Frame& frame)
  {
    const auto clear = [&]()
    {
      frame.stream_object = {};
      frame.stream_buffer = {};
      frame.stream_op = StreamOp::NONE;
      frame.stream_waiting = false;
    };

    const StreamOp op = frame.stream_op;
    const bool writing = op == StreamOp::WRITE_ARRAY || op == StreamOp::WRITE_VALUE;
    if (frame.stream_waiting)
    {
      frame.stream_waiting = false;
      if (writing)
      {
        --frame.stream_remaining;
        ++frame.stream_offset;
        if (!frame.stream_remaining)
        {
          clear();
          return true;
        }
      }
      else
      {
        if (_top <= frame.stack || _slots[_top - 1].kind != Kind::INT)
        {
          clear();
          return false;
        }

        const uint32_t byte = _slots[--_top].bits;
        if (byte == UINT32_MAX)
        {
          const uint32_t done = frame.stream_done;
          clear();
          if (op == StreamOp::READ_ARRAY)
          {
            _slots[_top++] = {done ? done : UINT32_MAX, Kind::INT};
            return true;
          }
          if (op == StreamOp::SKIP)
          {
            setLong(_slots.get() + _top, done);
            _top += 2;
            return true;
          }
          if (op == StreamOp::SKIP_BYTES)
          {
            _slots[_top++] = {done, Kind::INT};
            return true;
          }
          return raiseException("java/io/EOFException");
        }

        if (op == StreamOp::READ_ARRAY || op == StreamOp::READ_FULL)
        {
          uint32_t cap = 0;
          uint8_t* buf = _heap.bytes(frame.stream_buffer, cap);
          if (!buf || frame.stream_offset >= cap)
          {
            clear();
            return false;
          }
          buf[frame.stream_offset++] = byte;
          ++frame.stream_done;
          --frame.stream_remaining;
          if (!frame.stream_remaining)
          {
            const uint32_t done = frame.stream_done;
            clear();
            if (op == StreamOp::READ_ARRAY)
              _slots[_top++] = {done, Kind::INT};

            return true;
          }
        }
        else if (op == StreamOp::SKIP || op == StreamOp::SKIP_BYTES)
        {
          ++frame.stream_done;
          --frame.stream_remaining;
          if (!frame.stream_remaining)
          {
            const uint32_t done = frame.stream_done;
            clear();
            if (op == StreamOp::SKIP)
            {
              setLong(_slots.get() + _top, done);
              _top += 2;
            }
            else
            {
              _slots[_top++] = {done, Kind::INT};
            }
            return true;
          }
        }
        else if (op == StreamOp::READ_UTF_LEN)
        {
          frame.stream_value = (frame.stream_value << 8) | (byte & 0xffu);
          --frame.stream_remaining;
          if (!frame.stream_remaining)
          {
            const uint32_t len = static_cast<uint32_t>(frame.stream_value & 0xffffu);
            if (!len)
            {
              clear();
              const Slot str = decode("", true);
              if (str.kind != Kind::STRING)
                return false;

              _slots[_top++] = str;
              return true;
            }
            frame.stream_buffer = allocate(len, 8);
            if (frame.stream_buffer.kind != Kind::ARRAY)
            {
              clear();
              return false;
            }
            frame.stream_op = StreamOp::READ_UTF_DATA;
            frame.stream_offset = 0;
            frame.stream_remaining = len;
          }
        }
        else if (op == StreamOp::READ_UTF_DATA)
        {
          uint32_t cap = 0;
          uint8_t* buf = _heap.bytes(frame.stream_buffer, cap);
          if (!buf || frame.stream_offset >= cap)
          {
            clear();
            return false;
          }
          buf[frame.stream_offset++] = byte;
          --frame.stream_remaining;
          if (!frame.stream_remaining)
          {
            const Slot str = decode({reinterpret_cast<const char*>(buf), cap}, true);
            clear();
            if (str.kind != Kind::STRING)
              return raiseException("java/io/UTFDataFormatException");

            _slots[_top++] = str;
            return true;
          }
        }
        else
        {
          frame.stream_value = (frame.stream_value << 8) | (byte & 0xffu);
          --frame.stream_remaining;
          if (!frame.stream_remaining)
          {
            const uint64_t val = frame.stream_value;
            clear();
            if (op == StreamOp::READ_LONG)
            {
              setLong(_slots.get() + _top, val);
              _top += 2;
            }
            else
            {
              uint32_t out = static_cast<uint32_t>(val);
              if (op == StreamOp::READ_BOOL)
                out = out != 0;
              else if (op == StreamOp::READ_BYTE && (out & 0x80u))
                out |= 0xffffff00u;
              else if (op == StreamOp::READ_SHORT && (out & 0x8000u))
                out |= 0xffff0000u;

              _slots[_top++] = {out, Kind::INT};
            }
            return true;
          }
        }
      }
    }

    const LoadedClass* stream_class = _heap.classOf(frame.stream_object);
    MethodCode code;
    if (writing)
    {
      uint32_t out_byte = 0;
      if (frame.stream_op == StreamOp::WRITE_ARRAY)
      {
        uint32_t cap = 0;
        const uint8_t* buf = _heap.bytes(frame.stream_buffer, cap);
        if (!buf || frame.stream_offset >= cap)
        {
          clear();
          return false;
        }
        out_byte = buf[frame.stream_offset];
      }
      else
      {
        out_byte = static_cast<uint32_t>((frame.stream_value >> ((frame.stream_remaining - 1) * 8)) & 0xffu);
      }
      const ClassFile* owner = lookup(stream_class, "write", "(I)V", code);
      if (!owner || (code.access & 8) || _top + 2 > frame.limit)
      {
        clear();
        return false;
      }
      _slots[_top++] = frame.stream_object;
      _slots[_top++] = {out_byte, Kind::INT};
      frame.stream_waiting = true;
      return enter(*owner, "write", code, 2, "V");
    }

    const ClassFile* owner = lookup(stream_class, "read", "()I", code);
    if (!owner || (code.access & 8) || _top >= frame.limit)
    {
      clear();
      return false;
    }
    _slots[_top++] = frame.stream_object;
    frame.stream_waiting = true;
    return enter(*owner, "read", code, 1, "I");
  }

  bool Machine::startJavaStream(Frame& frame, MemberRef method, Slot stream_target, uint16_t count, std::string_view& exception)
  {
    const auto [owner, name, signature] = method;
    Slot* values = _slots.get() + _top - count;
    const bool wrapped = values[0].bits != stream_target.bits;
    MethodCode code;
    const LoadedClass* target_class = _heap.classOf(stream_target);
    if (wrapped && (name == "read" || name == "write" || name == "skip" || name == "available" || name == "close" || name == "flush" || name == "mark" || name == "reset" || name == "markSupported"))
    {
      const ClassFile* declaring = lookup(target_class, name, signature, code);
      if (declaring && !(code.access & 8))
      {
        values[0] = stream_target;
        const auto pos = signature.find(')');
        return enter(*declaring, name, code, count, pos != signature.npos ? signature.substr(pos + 1) : "V");
      }
    }

    const bool is_output = instanceOf(stream_target, OUTPUT_STREAM);
    if (is_output)
    {
      if ((name == "close" || name == "flush") && signature == "()V")
      {
        _top -= count;
        return true;
      }
      if (name == "write" && signature == "(I)V")
      {
        const ClassFile* declaring = lookup(target_class, "write", "(I)V", code);
        if (!declaring || (code.access & 8))
          return false;

        values[0] = stream_target;
        return enter(*declaring, "write", code, count, "V");
      }
      if (name == "write" && (signature == "([B)V" || signature == "([BII)V"))
      {
        if (values[1].kind == Kind::NIL)
        {
          exception = NULL_POINTER;
          return false;
        }
        uint32_t capacity = 0;
        if (!_heap.bytes(values[1], capacity))
          return false;

        const bool range = signature == "([BII)V";
        const uint32_t offset = range ? values[2].bits : 0;
        const uint32_t length = range ? values[3].bits : capacity;
        if (offset > capacity || length > capacity - offset)
        {
          exception = "java/lang/IndexOutOfBoundsException";
          return false;
        }
        if (!range)
        {
          const ClassFile* declaring = lookup(target_class, "write", "([BII)V", code);
          if (declaring && !(code.access & 8) && _top - count + 4 <= frame.limit)
          {
            const Slot arr = values[1];
            _top -= count;
            _slots[_top++] = stream_target;
            _slots[_top++] = arr;
            _slots[_top++] = {0, Kind::INT};
            _slots[_top++] = {capacity, Kind::INT};
            return enter(*declaring, "write", code, 4, "V");
          }
        }
        if (!length)
        {
          _top -= count;
          return true;
        }
        frame.stream_object = stream_target;
        frame.stream_buffer = values[1];
        frame.stream_offset = offset;
        frame.stream_remaining = length;
        frame.stream_op = StreamOp::WRITE_ARRAY;
        frame.stream_waiting = false;
        _top -= count;
        return true;
      }
      if (owner == DATA_OUTPUT && name == "writeUTF" && signature == "(Ljava/lang/String;)V")
      {
        if (values[1].kind == Kind::NIL)
        {
          exception = NULL_POINTER;
          return false;
        }
        const auto text = _heap.stringValue(values[1]);
        uint32_t utf_len = 0;
        for (const char16_t ch : text)
          utf_len += (ch >= 1 && ch <= 0x7f) ? 1 : (ch <= 0x7ff ? 2 : 3);

        if (utf_len > 65535)
        {
          exception = "java/io/IOException";
          return false;
        }
        const Slot buf_slot = allocate(2 + utf_len, 8);
        uint32_t cap = 0;
        uint8_t* bytes = _heap.bytes(buf_slot, cap);
        if (!bytes)
          return false;

        uint32_t pos = 0;
        bytes[pos++] = utf_len >> 8;
        bytes[pos++] = utf_len & 0xff;
        for (const char16_t ch : text)
        {
          if (ch >= 1 && ch <= 0x7f)
          {
            bytes[pos++] = ch;
          }
          else if (ch <= 0x7ff)
          {
            bytes[pos++] = 0xc0 | (ch >> 6);
            bytes[pos++] = 0x80 | (ch & 0x3f);
          }
          else
          {
            bytes[pos++] = 0xe0 | (ch >> 12);
            bytes[pos++] = 0x80 | ((ch >> 6) & 0x3f);
            bytes[pos++] = 0x80 | (ch & 0x3f);
          }
        }
        frame.stream_object = stream_target;
        frame.stream_buffer = buf_slot;
        frame.stream_offset = 0;
        frame.stream_remaining = cap;
        frame.stream_op = StreamOp::WRITE_ARRAY;
        frame.stream_waiting = false;
        _top -= count;
        return true;
      }
      if (owner == DATA_OUTPUT &&
          ((name == "writeLong" && signature == "(J)V") ||
           ((name == "writeInt" || name == "writeShort" || name == "writeChar" || name == "writeByte") && signature == "(I)V") ||
           (name == "writeBoolean" && signature == "(Z)V")))
      {
        const uint32_t bytes_count = name == "writeLong" ? 8 :
                                                           (name == "writeInt" ? 4 : (name == "writeShort" || name == "writeChar" ? 2 : 1));
        frame.stream_value = name == "writeLong" ? longBits(values + 1) :
                                                   (name == "writeBoolean" ? (values[1].bits != 0) : values[1].bits);
        frame.stream_object = stream_target;
        frame.stream_buffer = {};
        frame.stream_offset = 0;
        frame.stream_remaining = bytes_count;
        frame.stream_op = StreamOp::WRITE_VALUE;
        frame.stream_waiting = false;
        _top -= count;
        return true;
      }
      return false;
    }

    if (name == "available" && signature == "()I")
    {
      _top -= count;
      _slots[_top++] = {0, Kind::INT};
      return true;
    }
    if (name == "close" && signature == "()V")
    {
      _top -= count;
      return true;
    }
    if (name == "markSupported" && signature == "()Z")
    {
      _top -= count;
      _slots[_top++] = {0, Kind::INT};
      return true;
    }
    if (name == "mark" && signature == "(I)V")
    {
      _top -= count;
      return true;
    }
    if (name == "reset" && signature == "()V")
    {
      exception = "java/io/IOException";
      return false;
    }
    if (name == "skip" && signature == "(J)J")
    {
      const uint64_t n = longBits(values + 1);
      if (static_cast<int64_t>(n) <= 0)
      {
        _top -= count;
        setLong(_slots.get() + _top, 0);
        _top += 2;
        return true;
      }
      frame.stream_object = stream_target;
      frame.stream_buffer = {};
      frame.stream_remaining = n > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(n);
      frame.stream_done = 0;
      frame.stream_op = StreamOp::SKIP;
      frame.stream_waiting = false;
      _top -= count;
      return true;
    }
    if (owner == DATA_INPUT && name == "skipBytes" && signature == "(I)I")
    {
      const int32_t n = static_cast<int32_t>(values[1].bits);
      if (n <= 0)
      {
        _top -= count;
        _slots[_top++] = {0, Kind::INT};
        return true;
      }
      frame.stream_object = stream_target;
      frame.stream_buffer = {};
      frame.stream_remaining = static_cast<uint32_t>(n);
      frame.stream_done = 0;
      frame.stream_op = StreamOp::SKIP_BYTES;
      frame.stream_waiting = false;
      _top -= count;
      return true;
    }

    const bool full = name == "readFully" && (signature == "([B)V" || signature == "([BII)V");
    if (full || (name == "read" && (signature == "([B)I" || signature == "([BII)I")))
    {
      if (values[1].kind == Kind::NIL)
      {
        exception = NULL_POINTER;
        return false;
      }
      uint32_t capacity = 0;
      if (!_heap.bytes(values[1], capacity))
        return false;

      const bool range = signature[3] == 'I';
      const uint32_t offset = range ? values[2].bits : 0;
      const uint32_t length = range ? values[3].bits : capacity;
      if (offset > capacity || length > capacity - offset)
      {
        exception = "java/lang/IndexOutOfBoundsException";
        return false;
      }
      if (!full && !range)
      {
        const ClassFile* declaring = lookup(target_class, "read", "([BII)I", code);
        if (declaring && !(code.access & 8) && _top - count + 4 <= frame.limit)
        {
          const Slot arr = values[1];
          _top -= count;
          _slots[_top++] = stream_target;
          _slots[_top++] = arr;
          _slots[_top++] = {0, Kind::INT};
          _slots[_top++] = {capacity, Kind::INT};
          return enter(*declaring, "read", code, 4, "I");
        }
      }
      if (!length)
      {
        _top -= count;
        if (!full)
          _slots[_top++] = {0, Kind::INT};

        return true;
      }
      frame.stream_object = stream_target;
      frame.stream_buffer = values[1];
      frame.stream_offset = offset;
      frame.stream_remaining = length;
      frame.stream_done = 0;
      frame.stream_op = full ? StreamOp::READ_FULL : StreamOp::READ_ARRAY;
      frame.stream_waiting = false;
      _top -= count;
      return true;
    }

    if (owner == DATA_INPUT)
    {
      StreamOp op = StreamOp::NONE;
      uint32_t bytes_count = 0;
      if (name == "readBoolean" && signature == "()Z")
      {
        op = StreamOp::READ_BOOL;
        bytes_count = 1;
      }
      else if (name == "readByte" && signature == "()B")
      {
        op = StreamOp::READ_BYTE;
        bytes_count = 1;
      }
      else if (name == "readUnsignedByte" && signature == "()I")
      {
        op = StreamOp::READ_UBYTE;
        bytes_count = 1;
      }
      else if (name == "readShort" && signature == "()S")
      {
        op = StreamOp::READ_SHORT;
        bytes_count = 2;
      }
      else if (name == "readUnsignedShort" && signature == "()I")
      {
        op = StreamOp::READ_USHORT;
        bytes_count = 2;
      }
      else if (name == "readChar" && signature == "()C")
      {
        op = StreamOp::READ_CHAR;
        bytes_count = 2;
      }
      else if (name == "readInt" && signature == "()I")
      {
        op = StreamOp::READ_INT;
        bytes_count = 4;
      }
      else if (name == "readLong" && signature == "()J")
      {
        op = StreamOp::READ_LONG;
        bytes_count = 8;
      }
      else if (name == "readUTF" && signature == "()Ljava/lang/String;")
      {
        op = StreamOp::READ_UTF_LEN;
        bytes_count = 2;
      }
      if (op != StreamOp::NONE)
      {
        frame.stream_object = stream_target;
        frame.stream_buffer = {};
        frame.stream_value = 0;
        frame.stream_remaining = bytes_count;
        frame.stream_op = op;
        frame.stream_waiting = false;
        _top -= count;
        return true;
      }
    }
    return false;
  }

  bool Machine::dispatchObject(uint8_t opcode, MemberRef method, uint16_t args)
  {
    const auto [owner, name, signature] = method;
    if (opcode != 0xb6 && !(opcode == 0xb7 && owner == OBJECT_CLASS))
      return false;

    Slot* values = _slots.get() + _top - args;
    const Slot self = values[0];
    if (args == 1 && name == "toString" && signature == "()Ljava/lang/String;")
    {
      if (opcode == 0xb6 && self.kind == Kind::STRING)
        return true;

      if (opcode == 0xb6 && instanceOf(self, STRING_BUFFER))
      {
        Slot out{};
        if (!stringOp({STRING_BUFFER, name, signature}, values, out))
          return false;

        _slots[_top - 1] = out;
        return true;
      }
      if (opcode == 0xb6 && (instanceOf(self, INTEGER) || instanceOf(self, SHORT)))
      {
        const Slot* number = _heap.field(self, 0);
        if (!number || number->kind != Kind::INT)
          return false;

        char buf[16];
        const int len = snprintf(buf, sizeof(buf), "%d", static_cast<int>(number->bits));
        if (len <= 0 || len >= static_cast<int>(sizeof(buf)))
          return false;

        const Slot str = decode({buf, static_cast<size_t>(len)});
        if (str.kind != Kind::STRING)
          return false;

        _slots[_top - 1] = str;
        return true;
      }
      if (opcode == 0xb6 && self.kind == Kind::OBJECT && instanceOf(self, THROWABLE))
      {
        const LoadedClass* type = _heap.classOf(self);
        const Slot* msg = _heap.field(self, 0);
        const auto message = msg && msg->kind == Kind::STRING ? _heap.stringValue(*msg) : std::u16string_view{};
        const uint32_t length = type->name.size() + (msg && msg->kind == Kind::STRING ? 2 + message.size() : 0);
        const Slot str = allocate(length);
        if (str.kind != Kind::STRING)
          return false;

        uint32_t capacity = 0;
        char16_t* text = _heap.chars(str, capacity);
        uint32_t pos = 0;
        for (const char ch : type->name)
          text[pos++] = ch == '/' ? '.' : static_cast<unsigned char>(ch);
        if (msg && msg->kind == Kind::STRING)
        {
          text[pos++] = ':';
          text[pos++] = ' ';
          std::copy(message.begin(), message.end(), text + pos);
        }
        _slots[_top - 1] = str;
        return true;
      }
      Frame& frame = _frames[_depth - 1];
      if (!frame.object_ready && self.kind == Kind::OBJECT)
      {
        MethodCode code;
        const ClassFile* declaring = lookup(_heap.classOf(self), "hashCode", "()I", code);
        if (declaring)
        {
          if (code.access & 8)
            return false;

          frame.object_string = self;
          frame.object_pending = true;
          return enter(*declaring, "hashCode", code, 1, "I");
        }
      }

      String text;
      if (self.kind == Kind::OBJECT)
      {
        const LoadedClass* type = _heap.classOf(self);
        text.concat(type->name.data(), type->name.size());
        text.replace('/', '.');
      }
      else if (self.kind == Kind::ARRAY)
      {
        const char type = _heap.elementType(self);
        const auto component = _heap.component(self);
        text = "[";
        if (type == 'L')
        {
          if (component.empty())
            return false;

          if (component.front() != '[')
            text += 'L';
          if (!text.concat(component.data(), component.size()))
            return false;
          if (component.front() != '[')
            text += ';';
          text.replace('/', '.');
        }
        else if (type)
        {
          text += type;
        }
        else
        {
          return false;
        }
      }
      else if (self.kind == Kind::STRING)
        text = "java.lang.String";
      else if (self.kind == Kind::CLASS)
        text = "java.lang.Class";
      else if (self.kind == Kind::IMAGE)
        text = "javax.microedition.lcdui.Image";
      else if (self.kind == Kind::PEN)
        text = "javax.microedition.lcdui.Graphics";
      else if (self.kind == Kind::DEVICE)
        text = "javax.microedition.lcdui.Display";
      else if (self.kind == Kind::FONT)
        text = "javax.microedition.lcdui.Font";
      else
      {
        text = "java.lang.Object";
      }
      char suffix[16];
      const uint32_t hash = frame.object_ready ? frame.object_hash : self.bits ^ (static_cast<uint32_t>(self.kind) * 2654435761u);
      frame.object_ready = false;
      snprintf(suffix, sizeof(suffix), "@%x", static_cast<unsigned>(hash));
      text += suffix;
      const Slot str = decode({text.c_str(), text.length()});
      if (str.kind != Kind::STRING)
        return false;

      _slots[_top - 1] = str;
      return true;
    }

    if (args == 1 && name == "hashCode" && signature == "()I")
    {
      uint32_t hash = 0;
      if (opcode == 0xb6 && self.kind == Kind::STRING)
      {
        for (const char16_t unit : _heap.stringValue(self))
          hash = hash * 31u + unit;
      }
      else if (opcode == 0xb6 && (instanceOf(self, INTEGER) || instanceOf(self, SHORT)))
      {
        const Slot* number = _heap.field(self, 0);
        if (!number || number->kind != Kind::INT)
          return false;

        hash = number->bits;
      }
      else
      {
        hash = self.bits ^ (static_cast<uint32_t>(self.kind) * 2654435761u);
      }
      _slots[_top - 1] = {hash, Kind::INT};
      return true;
    }

    if (args == 2 && name == "equals" && signature == "(Ljava/lang/Object;)Z")
    {
      const Slot other = values[1];
      bool equal = false;
      if (opcode == 0xb6 && self.kind == Kind::STRING)
        equal = other.kind == Kind::STRING && _heap.stringValue(self) == _heap.stringValue(other);
      else if (opcode == 0xb6 && instanceOf(self, INTEGER))
        equal = instanceOf(other, INTEGER) && _heap.field(self, 0)->bits == _heap.field(other, 0)->bits;
      else if (opcode == 0xb6 && instanceOf(self, SHORT))
        equal = instanceOf(other, SHORT) && _heap.field(self, 0)->bits == _heap.field(other, 0)->bits;
      else
        equal = self.kind == other.kind && self.bits == other.bits;

      _slots[_top - 2] = {equal, Kind::INT};
      --_top;
      return true;
    }

    return false;
  }

  bool Machine::invoke(Frame& frame, uint8_t opcode, MemberRef method, const LoadedClass* resolved_owner)
  {
    const auto [owner, name, signature] = method;
    if (owner.empty() || name.empty() || signature.empty()) [[unlikely]]
      return false;

    const bool is_static = opcode == 0xb8;
    const uint16_t available = _top - frame.stack;
    Slot* end = _slots.get() + _top;

    // Ранній вихід для гарячих методів Graphics (окрім текстових/шрифтових).
    if (owner == GRAPHICS && opcode == 0xb6 && name != "getFont" && name != "setFont" &&
        name != "drawString" && name != "drawSubstring" && name != "drawChar" && name != "drawChars")
      return draw(method, available);

    // Швидкий шлях для методів із байткодом JAR без проходу нативних перевірок.
    if (name != "<clinit>" && signature.front() == '(' &&
        (name != "<init>" || (opcode == 0xb7 && signature.back() == 'V')))
    {
      const uintptr_t signature_hash = reinterpret_cast<uintptr_t>(signature.data()) >> 2;
      SignatureCache& cached_signature = _signature_cache[signature_hash & (std::size(_signature_cache) - 1)];
      uint16_t args = !is_static;
      std::string_view result;
      bool valid_signature = true;
      if (cached_signature.signature.data() == signature.data() && cached_signature.signature.size() == signature.size())
      {
        args += cached_signature.arguments;
        result = cached_signature.result;
      }
      else
      {
        auto remaining = signature.substr(1);
        uint16_t arguments = 0;
        while (!remaining.empty() && remaining.front() != ')')
        {
          const auto type = takeType(remaining);
          if (type.empty()) [[unlikely]]
          {
            valid_signature = false;
            break;
          }

          arguments += wide(type) ? 2 : 1;
          if (arguments > 255) [[unlikely]]
          {
            valid_signature = false;
            break;
          }
        }
        if (valid_signature && !remaining.empty())
        {
          result = remaining.substr(1);
          remaining = result;
          if (result != "V" && (takeType(remaining).empty() || !remaining.empty())) [[unlikely]]
            valid_signature = false;
        }
        else
        {
          valid_signature = false;
        }

        if (valid_signature)
        {
          cached_signature = {signature, result, arguments};
          args += arguments;
        }
      }

      if (valid_signature && args <= 255 && args <= available)
      {
        const Slot* values = end - args;
        const LoadedClass* fast_target = nullptr;
        const LoadedClass* receiver_class = nullptr;
        bool receiver_verified = is_static;
        if (is_static)
        {
          fast_target = resolved_owner;
        }
        else if (values[0].kind == Kind::OBJECT)
        {
          receiver_class = _heap.classOf(values[0]);
          if (opcode == 0xb7)
          {
            for (const LoadedClass* current = receiver_class; current && current->source; current = current->parent)
              if (current->name == owner)
              {
                fast_target = current;
                receiver_verified = true;
                break;
              }
          }
          else
          {
            fast_target = receiver_class;
            receiver_verified = receiver_class && receiver_class->name == owner;
          }
        }

        if (fast_target && fast_target->source)
        {
          MethodCode code;
          const ClassFile* declaring = lookup(fast_target, name, signature, code);
          if (declaring)
          {
            if (static_cast<bool>(code.access & 8) != is_static) [[unlikely]]
            {
              log_e("JME: тип виклику методу %.*s не відповідає його оголошенню", static_cast<int>(name.size()), name.data());
              return false;
            }
            if (!receiver_verified && !instanceOf(values[0], owner)) [[unlikely]]
              return false;
            if (opcode == 0xb9 && (frame.code.bytes[frame.pc - 2] != args || frame.code.bytes[frame.pc - 1])) [[unlikely]]
              return false;

            auto remaining = signature.substr(1);
            for (uint16_t i = !is_static; i < args;)
            {
              const auto type = takeType(remaining);
              if (wide(type) ? !widePair(values + i, type.front()) : !accepts(values[i], type)) [[unlikely]]
                return false;

              i += wide(type) ? 2 : 1;
            }
            return enter(*declaring, name, code, args, result);
          }
        }
      }
    }
    if (owner == DIRECT_UTILS && is_static && name == "getDirectGraphics" &&
        signature == "(Ljavax/microedition/lcdui/Graphics;)Lcom/nokia/mid/ui/DirectGraphics;")
    {
      if (!available) [[unlikely]]
        return false;
      if (end[-1].kind == Kind::NIL)
        return raiseException(NULL_POINTER);

      return instanceOf(end[-1], GRAPHICS);
    }

    if (owner == DEVICE_CONTROL && is_static)
    {
      if (name == "setLights" && signature == "(II)V" && available >= 2 &&
          end[-2].kind == Kind::INT && end[-1].kind == Kind::INT)
        _top -= 2;
      else if (name == "startVibra" && signature == "(IJ)V" && available >= 3 &&
               end[-3].kind == Kind::INT && widePair(end - 2, 'J'))
        _top -= 3;
      else if (name != "stopVibra" || signature != "()V")
        return false;

      return true;
    }
    if (opcode == 0xb6 && ((name == "wait" && (signature == "()V" || signature == "(J)V" || signature == "(JI)V")) || ((name == "notify" || name == "notifyAll") && signature == "()V")))
    {
      const uint16_t args = signature == "(JI)V" ? 4 : signature == "(J)V" ? 3 :
                                                                             1;
      if (available < args) [[unlikely]]
        return false;

      const Slot* values = end - args;
      if (values[0].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (!instanceOf(values[0], owner) || (args > 1 && !widePair(values + 1, 'J')) ||
          (args == 4 && values[3].kind != Kind::INT)) [[unlikely]]
        return false;

      const Slot object = values[0];
      auto monitor = std::find_if(_monitors.begin(), _monitors.end(), [&](const Monitor& entry)
                                  { return entry.object.kind == object.kind && entry.object.bits == object.bits; });
      if (monitor == _monitors.end() || monitor->owner != _active)
        return raiseException("java/lang/IllegalMonitorStateException");

      if (name == "wait")
      {
        uint64_t duration = args > 1 ? longBits(values + 1) : 0;
        if (duration > INT64_MAX || (args == 4 && values[3].bits > 999999))
          return raiseException("java/lang/IllegalArgumentException");
        if (args == 4 && values[3].bits)
          ++duration;

        bool& interrupted = _active ? _active->interrupted : _main_interrupted;
        if (interrupted)
        {
          interrupted = false;
          return raiseException("java/lang/InterruptedException");
        }

        _now += static_cast<uint32_t>(millis()) - static_cast<uint32_t>(_now);
        WaitState& wait = _active ? _active->wait : _main_wait;
        wait.object = object;
        wait.depth = monitor->depth;
        wait.deadline = !duration || duration > UINT64_MAX - _now ? UINT64_MAX : _now + duration;
        wait.notified = false;
        _monitors.erase(monitor);
        _top -= args;
        _yielded = true;
        return true;
      }

      _now += static_cast<uint32_t>(millis()) - static_cast<uint32_t>(_now);
      const auto notify = [&](WaitState& wait) -> bool
      {
        if (wait.notified || wait.interrupted || _now >= wait.deadline || wait.object.kind != object.kind || wait.object.bits != object.bits) [[unlikely]]
          return false;

        wait.notified = true;
        return true;
      };
      bool notified = notify(_main_wait);
      for (auto& worker : _workers)
      {
        if (notified && name == "notify")
          break;
        notified = notify(worker->wait) || notified;
      }
      _top -= args;
      return true;
    }

    if (owner == THREAD && is_static && name == "interrupted" && signature == "()Z")
    {
      if (_top >= frame.limit) [[unlikely]]
        return false;

      bool& interrupted = _active ? _active->interrupted : _main_interrupted;
      _slots[_top++] = {interrupted, Kind::INT};
      interrupted = false;
      return true;
    }

    if ((opcode == 0xb6 || (opcode == 0xb7 && owner == THREAD)) &&
        name == "isAlive" && signature == "()Z" &&
        (owner == THREAD || (available && instanceOf(end[-1], THREAD))))
    {
      if (!available) [[unlikely]]
        return false;
      if (end[-1].kind == Kind::NIL) [[unlikely]]
        return raiseException(NULL_POINTER);
      if (!instanceOf(end[-1], THREAD) || !instanceOf(end[-1], owner)) [[unlikely]]
        return false;

      const Slot target = end[-1];
      MethodCode code;
      const ClassFile* declaring = opcode == 0xb6 ? lookup(_heap.classOf(target), name, signature, code) : nullptr;
      if (declaring)
        return !(code.access & 8) && enter(*declaring, name, code, 1, "Z");

      bool alive = _main_thread.kind == Kind::OBJECT && _main_thread.bits == target.bits && _stage != Stage::STOP;
      if (!alive)
      {
        for (const auto& worker : _workers)
        {
          const Slot thread = (worker->timer || worker->bluetooth_callback) ? worker->thread : worker->owner;
          const uint16_t depth = worker.get() == _active ? _depth : worker->depth;
          if (thread.kind == Kind::OBJECT && thread.bits == target.bits && (!worker->cancelled || depth))
          {
            alive = true;
            break;
          }
        }
      }
      end[-1] = {alive, Kind::INT};
      return true;
    }

    if ((opcode == 0xb6 || (opcode == 0xb7 && owner == THREAD)) &&
        (name == "interrupt" || name == "isInterrupted") &&
        (signature == "()V" || signature == "()Z") &&
        (owner == THREAD || (available && instanceOf(end[-1], THREAD))))
    {
      if (!available || end[-1].kind == Kind::NIL)
        return available && raiseException(NULL_POINTER);
      if (!instanceOf(end[-1], THREAD) || !instanceOf(end[-1], owner) ||
          (name == "interrupt" ? signature != "()V" : signature != "()Z")) [[unlikely]]
        return false;

      const Slot target = end[-1];
      MethodCode code;
      const ClassFile* declaring = opcode == 0xb6 ? lookup(_heap.classOf(target), name, signature, code) : nullptr;
      if (declaring)
        return !(code.access & 8) && enter(*declaring, name, code, 1, signature == "()Z" ? "Z" : "V");

      Worker* worker = nullptr;
      const bool main = _main_thread.kind == Kind::OBJECT && _main_thread.bits == target.bits;
      if (!main)
        for (const auto& candidate : _workers)
          if ((!candidate->cancelled || candidate->depth) &&
              ((candidate->timer || candidate->bluetooth_callback) ? candidate->thread : candidate->owner).bits == target.bits &&
              ((candidate->timer || candidate->bluetooth_callback) ? candidate->thread : candidate->owner).kind == Kind::OBJECT)
          {
            worker = candidate.get();
            break;
          }

      if (name == "isInterrupted")
      {
        end[-1] = {main ? _main_interrupted : worker && worker->interrupted, Kind::INT};
        return true;
      }

      if (main || worker)
      {
        bool& interrupted = main ? _main_interrupted : worker->interrupted;
        bool& sleeping = main ? _main_sleeping : worker->sleeping;
        bool& pending = main ? _main_interrupt_exception : worker->interrupt_exception;
        WaitState& wait = main ? _main_wait : worker->wait;
        uint64_t& wake = main ? (_active ? _active->wake : _wake) : (worker == _active ? _wake : worker->wake);
        _now += static_cast<uint32_t>(millis()) - static_cast<uint32_t>(_now);
        if (sleeping && wake > _now)
        {
          interrupted = false;
          pending = true;
          wake = 0;
        }
        else
        {
          interrupted = true;
          if (wait.object.kind != Kind::EMPTY && !wait.notified && _now < wait.deadline)
            wait.interrupted = true;
        }
      }
      --_top;
      return true;
    }

    if (owner == THREAD && is_static && name == "currentThread" && signature == "()Ljava/lang/Thread;")
    {
      if (_top >= frame.limit) [[unlikely]]
        return false;

      if (_active && !_active->timer && !_active->bluetooth_callback)
      {
        _slots[_top++] = _active->owner;
        return true;
      }

      Slot& thread = _active ? _active->thread : _main_thread;
      if (thread.kind == Kind::EMPTY)
      {
        const LoadedClass* type = resolve(THREAD);
        if (!type) [[unlikely]]
          return false;

        thread = createObject(*type);
        Slot* state = _heap.field(thread, 0);
        if (!state) [[unlikely]]
          return false;

        state[0] = {1, Kind::INT};
        state[1] = {0, Kind::NIL};
        state[2] = {5, Kind::INT};
      }
      _slots[_top++] = thread;
      return true;
    }

    if (owner == THREAD && opcode == 0xb6 && name == "setPriority" && signature == "(I)V")
    {
      if (available < 2 || end[-1].kind != Kind::INT) [[unlikely]]
        return false;
      if (end[-2].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (!instanceOf(end[-2], THREAD)) [[unlikely]]
        return false;
      if (end[-1].bits < 1 || end[-1].bits > 10)
        return raiseException("java/lang/IllegalArgumentException");

      *_heap.field(end[-2], 2) = end[-1];
      _top -= 2;
      return true;
    }

    if (owner == THREAD && opcode == 0xb6 && name == "getPriority" && signature == "()I")
    {
      if (!available) [[unlikely]]
        return false;
      if (end[-1].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (!instanceOf(end[-1], THREAD)) [[unlikely]]
        return false;

      end[-1] = *_heap.field(end[-1], 2);
      return end[-1].kind == Kind::INT;
    }

    if (opcode == 0xb6 && name == "notifyDestroyed" && signature == "()V" && available &&
        instanceOf(end[-1], MIDLET) && instanceOf(end[-1], owner))
    {
      --_top;
      _status = Status::FINISHED;
      return true;
    }

    if (opcode == 0xb6 && name == "getAppProperty" && signature == "(Ljava/lang/String;)Ljava/lang/String;" &&
        available >= 2 && instanceOf(end[-2], MIDLET) && instanceOf(end[-2], owner) && end[-1].kind == Kind::STRING)
    {
      const auto key = _heap.stringValue(end[-1]);
      char ascii[70];
      Resource value;
      if (!key.empty() && key.size() <= sizeof(ascii) &&
          std::all_of(key.begin(), key.end(), [](char16_t ch)
                      { return ch > ' ' && ch < 127 && ch != ':'; }))
      {
        std::copy(key.begin(), key.end(), ascii);
        if (!_jar.property({ascii, key.size()}, value)) [[unlikely]]
          return false;
      }

      end[-2] = value.data ? decode({reinterpret_cast<const char*>(value.data.get()), value.size}) : Slot{0, Kind::NIL};
      --_top;
      return end[-2].kind != Kind::EMPTY;
    }

    if (opcode == 0xb6 && name == "getClass" && signature == "()Ljava/lang/Class;" && available &&
        (owner == OBJECT_CLASS || instanceOf(end[-1], owner)))
    {
      if (end[-1].kind == Kind::NIL)
        return raiseException(NULL_POINTER);

      const LoadedClass* type = end[-1].kind == Kind::STRING ? resolve(STRING_CLASS) : _heap.classOf(end[-1]);
      for (uint32_t i = 0; i < _classes.size(); ++i)
        if (_classes[i].get() == type)
        {
          end[-1] = {i, Kind::CLASS};
          return true;
        }

      return false;
    }

    if (is_static && owner == "java/lang/Class" && name == "forName" && signature == "(Ljava/lang/String;)Ljava/lang/Class;")
    {
      if (!available || end[-1].kind == Kind::NIL)
        return available && raiseException(NULL_POINTER);
      if (end[-1].kind != Kind::STRING) [[unlikely]]
        return false;

      const auto text = _heap.stringValue(end[-1]);
      String class_name;
      for (const char16_t ch : text)
      {
        if (!ch || ch > 127 || ch == '/' || !class_name.concat(static_cast<char>(ch == '.' ? '/' : ch)))
          return raiseException("java/lang/ClassNotFoundException");
      }
      LoadedClass* type = resolve({class_name.c_str(), class_name.length()});
      if (!type)
        return raiseException("java/lang/ClassNotFoundException");

      const InitResult init = initialize(*type);
      if (init == InitResult::ERROR) [[unlikely]]
        return false;
      if (init == InitResult::THROWN)
        return true;
      if (init == InitResult::PENDING)
      {
        frame.pc -= 3;
        return true;
      }
      for (uint32_t i = 0; i < _classes.size(); ++i)
        if (_classes[i].get() == type)
        {
          end[-1] = {i, Kind::CLASS};
          return true;
        }
      return false;
    }

    if (opcode == 0xb6 && owner == "java/lang/Class" && name == "newInstance" && signature == "()Ljava/lang/Object;")
    {
      if (!available || end[-1].kind == Kind::NIL)
        return available && raiseException(NULL_POINTER);
      if (end[-1].kind != Kind::CLASS || end[-1].bits >= _classes.size()) [[unlikely]]
        return false;

      LoadedClass* type = _classes[end[-1].bits].get();
      const InitResult init = initialize(*type);
      if (init == InitResult::ERROR) [[unlikely]]
        return false;
      if (init == InitResult::THROWN)
        return true;
      if (init == InitResult::PENDING)
      {
        frame.pc -= 3;
        return true;
      }

      if (type->source)
      {
        const MethodCode code = type->source->findMethod("<init>", "()V");
        if (!type->source->isConcrete() || !code.bytes || (code.access & 8))
          return raiseException("java/lang/InstantiationException");

        const Slot obj = createObject(*type);
        if (obj.kind != Kind::OBJECT) [[unlikely]]
          return raiseException("java/lang/OutOfMemoryError");
        if (_top >= frame.limit) [[unlikely]]
          return false;

        _slots[_top - 1] = obj;
        _slots[_top++] = obj;
        return enter(*type->source, "<init>", code, 1);
      }

      if (type->name == STRING_CLASS)
      {
        const Slot ref = allocate(0);
        if (ref.kind != Kind::STRING) [[unlikely]]
          return raiseException("java/lang/OutOfMemoryError");
        _slots[_top - 1] = ref;
        return true;
      }

      const Slot obj = createObject(*type);
      if (obj.kind != Kind::OBJECT)
        return raiseException("java/lang/InstantiationException");
      if (_top >= frame.limit) [[unlikely]]
        return false;

      _slots[_top - 1] = obj;
      _slots[_top++] = obj;
      return invoke(frame, 0xb7, {type->name, "<init>", "()V"}, type);
    }

    if (opcode == 0xb6 && owner == "java/lang/Class" && name == "getResourceAsStream" &&
        signature == "(Ljava/lang/String;)Ljava/io/InputStream;")
    {
      if (available < 2 || end[-2].kind != Kind::CLASS || end[-2].bits >= _classes.size() || end[-1].kind != Kind::STRING) [[unlikely]]
        return false;

      String path;
      if (!resourcePath(_heap.stringValue(end[-1]), _classes[end[-2].bits]->name, path)) [[unlikely]]
        return false;

      Resource data = _jar.read(path.c_str(), MAX_RESOURCE_BYTES);
      if (!data.data)
      {
        end[-2] = {0, Kind::NIL};
        --_top;
        return true;
      }

      const LoadedClass* type = resolve(INPUT_STREAM);
      if (!type) [[unlikely]]
        return false;

      end[-2] = createObject(*type);
      Slot* fields = _heap.field(end[-2], 0);
      if (!fields) [[unlikely]]
        return false;

      fields[0] = _heap.adoptBytes(data);
      if (fields[0].kind == Kind::EMPTY)
      {
        collect();
        fields[0] = _heap.adoptBytes(data);
        if (fields[0].kind == Kind::EMPTY) [[unlikely]]
          return false;
      }

      fields[1] = {0, Kind::INT};
      --_top;
      return true;
    }

    if (opcode == 0xb6 && available && name == "getGraphics" && signature == "()Ljavax/microedition/lcdui/Graphics;" &&
        (owner == IMAGE_CLASS || (instanceOf(end[-1], GAME_CANVAS) && instanceOf(end[-1], owner))))
    {
      if (end[-1].kind == Kind::NIL)
        return raiseException(NULL_POINTER);

      const Slot* buffer = owner == IMAGE_CLASS ? end - 1 : _heap.field(end[-1], 1);
      if (!buffer || buffer->kind != Kind::IMAGE) [[unlikely]]
        return false;

      const ImageData image = _heap.image(*buffer);
      if (!image.writable)
        return raiseException("java/lang/IllegalStateException");

      Slot pen = _heap.allocateGraphics(*buffer);
      if (pen.kind == Kind::EMPTY)
      {
        collect();
        pen = _heap.allocateGraphics(*buffer);
        if (pen.kind == Kind::EMPTY) [[unlikely]]
        {
          log_e("JME: не вдалося створити Graphics для зображення");
          _heap.logAllocationFailure(1, sizeof(GraphicsState));
          return false;
        }
      }

      _heap.graphics(pen)->clip = {0, 0, image.width, image.height};
      end[-1] = pen;
      return true;
    }

    if (owner == IMAGE_CLASS && available)
    {
      if (is_static && name == "createImage" && signature == "([BII)Ljavax/microedition/lcdui/Image;")
      {
        if (available < 3 || end[-2].kind != Kind::INT || end[-1].kind != Kind::INT) [[unlikely]]
          return false;
        if (end[-3].kind == Kind::NIL)
          return raiseException(NULL_POINTER);

        uint32_t size = 0;
        uint8_t* data = _heap.bytes(end[-3], size);
        if (!data) [[unlikely]]
          return false;

        const uint32_t offset = end[-2].bits;
        const uint32_t length = end[-1].bits;
        if (offset > size || length > size - offset)
          return raiseException("java/lang/ArrayIndexOutOfBoundsException");

        Slot image{};
        if (!decodeImage(data + offset, length, image)) [[unlikely]]
          return false;

        if (image.kind == Kind::EMPTY)
          return raiseException("java/lang/IllegalArgumentException");

        end[-3] = image;
        _top -= 2;
        return true;
      }

      if (is_static && name == "createImage" && signature == "(Ljava/io/InputStream;)Ljavax/microedition/lcdui/Image;")
      {
        if (end[-1].kind == Kind::NIL)
          return raiseException(NULL_POINTER);
        if (!instanceOf(end[-1], INPUT_STREAM)) [[unlikely]]
          return false;

        Slot stream = end[-1];
        const LoadedClass* type = _heap.classOf(stream);
        MethodCode code;
        const ClassFile* reader = lookup(type, "read", "()I", code);
        if (!type) [[unlikely]]
          return false;

        uint16_t wrappers = 0;
        while (!reader && instanceOf(stream, DATA_INPUT))
        {
          if (++wrappers > MAX_FRAMES)
            return raiseException("java/io/IOException");

          const Slot* wrapper = _heap.field(stream, 0);
          if (!wrapper)
            return raiseException("java/io/IOException");

          stream = wrapper[0];
          type = _heap.classOf(stream);
          if (!type)
            return raiseException("java/io/IOException");

          reader = lookup(type, "read", "()I", code);
        }
        if (reader)
        {
          if (code.access & 8) [[unlikely]]
            return false;

          frame.image_stream = stream;
          frame.image_buffer = allocate(256, 8);
          if (frame.image_buffer.kind != Kind::ARRAY) [[unlikely]]
            return false;

          frame.image_size = 0;
          frame.image_chunk = 8;
          frame.image_pending = true;
          frame.image_waiting = false;
          return true;
        }
        if (type->name != INPUT_STREAM && !instanceOf(stream, BYTE_INPUT))
        {
          log_i("JME: Image.createImage: цей InputStream поки не підтримується");
          return raiseException("java/io/IOException");
        }

        Slot* fields = _heap.field(stream, 0);
        uint32_t size = 0;
        uint8_t* data = fields ? _heap.bytes(fields[0], size) : nullptr;
        const uint32_t limit = fields && instanceOf(stream, BYTE_INPUT) && fields[2].kind == Kind::INT ? std::min(size, fields[2].bits) : size;
        if (!data || fields[1].kind != Kind::INT || fields[1].bits > limit)
          return raiseException("java/io/IOException");

        const uint32_t offset = fields[1].bits;
        fields[1].bits = limit;
        Slot image{};
        if (!decodeImage(data + offset, limit - offset, image)) [[unlikely]]
          return false;

        if (image.kind == Kind::EMPTY)
          return raiseException("java/io/IOException");

        end[-1] = image;
        return true;
      }

      if (is_static && name == "createRGBImage" && signature == "([IIIZ)Ljavax/microedition/lcdui/Image;")
      {
        if (available < 4 || end[-3].kind != Kind::INT || end[-2].kind != Kind::INT || end[-1].kind != Kind::INT) [[unlikely]]
          return false;
        if (end[-4].kind == Kind::NIL)
          return raiseException(NULL_POINTER);

        uint32_t length = 0;
        const uint32_t* source = _heap.integers(end[-4], length);
        if (!source) [[unlikely]]
          return false;

        const uint32_t width = end[-3].bits;
        const uint32_t height = end[-2].bits;
        if (!width || !height || width > UINT16_MAX || height > UINT16_MAX)
          return raiseException("java/lang/IllegalArgumentException");

        const uint32_t count = width * height;
        if (count > length)
          return raiseException("java/lang/ArrayIndexOutOfBoundsException");

        const bool alpha = end[-1].bits != 0;
        const Slot ref = createImage(width, height, false, !alpha);
        if (ref.kind == Kind::EMPTY) [[unlikely]]
          return false;

        uint16_t* pixels = _heap.image(ref).pixels;
        for (uint32_t i = 0; i < count; ++i)
        {
          const uint32_t argb = source[i];
          const uint32_t a = alpha ? argb >> 24 : 255;
          if (!a)
          {
            pixels[i] = COLOR_TRANSPARENT;
            continue;
          }

          const uint32_t red = ((argb >> 16) & 255) * a / 255;
          const uint32_t green = ((argb >> 8) & 255) * a / 255;
          const uint32_t blue = (argb & 255) * a / 255;
          const uint16_t color = ((red & 0xf8) << 8) | ((green & 0xfc) << 3) | (blue >> 3);
          pixels[i] = alpha && color == COLOR_TRANSPARENT ? color ^ 1 : color;
        }
        end[-4] = ref;
        _top -= 3;
        return true;
      }

      if (is_static && name == "createImage" && signature == "(II)Ljavax/microedition/lcdui/Image;")
      {
        if (available < 2 || end[-2].kind != Kind::INT || end[-1].kind != Kind::INT) [[unlikely]]
          return false;

        const uint32_t width = end[-2].bits;
        const uint32_t height = end[-1].bits;
        if (!width || !height || width > UINT16_MAX || height > UINT16_MAX)
          return raiseException("java/lang/IllegalArgumentException");

        end[-2] = createImage(width, height, true);
        --_top;
        return end[-2].kind == Kind::IMAGE;
      }

      if (is_static && name == "createImage" && signature == "(Ljava/lang/String;)Ljavax/microedition/lcdui/Image;")
      {
        if (end[-1].kind == Kind::NIL)
          return raiseException(NULL_POINTER);
        if (end[-1].kind != Kind::STRING) [[unlikely]]
          return false;

        return loadImage(end[-1]);
      }

      if (opcode == 0xb6 && name == "getRGB" && signature == "([IIIIIII)V")
      {
        if (available < 8) [[unlikely]]
          return false;
        if (end[-8].kind == Kind::NIL || end[-7].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        if (end[-8].kind != Kind::IMAGE) [[unlikely]]
          return false;
        for (uint8_t i = 6; i > 0; --i)
          if (end[-i].kind != Kind::INT) [[unlikely]]
            return false;

        uint32_t length = 0;
        uint32_t* pixels = _heap.integers(end[-7], length);
        const ImageData image = _heap.image(end[-8]);
        if (!pixels || !image.pixels) [[unlikely]]
          return false;

        const int32_t offset = static_cast<int32_t>(end[-6].bits);
        const int32_t scan = static_cast<int32_t>(end[-5].bits);
        const int32_t x = static_cast<int32_t>(end[-4].bits);
        const int32_t y = static_cast<int32_t>(end[-3].bits);
        const int32_t width = static_cast<int32_t>(end[-2].bits);
        const int32_t height = static_cast<int32_t>(end[-1].bits);
        if (x < 0 || y < 0 || static_cast<int64_t>(x) + width > image.width ||
            static_cast<int64_t>(y) + height > image.height) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        if (width <= 0 || height <= 0)
        {
          _top -= 8;
          return true;
        }

        const uint32_t stride = scan < 0 ? 0u - static_cast<uint32_t>(scan) : static_cast<uint32_t>(scan);
        if (stride < static_cast<uint32_t>(width)) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        const int64_t last = static_cast<int64_t>(offset) + static_cast<int64_t>(height - 1) * scan;
        const int64_t first_index = std::min<int64_t>(offset, last);
        const int64_t last_index = std::max<int64_t>(offset, last) + width - 1;
        if (first_index < 0 || last_index >= length) [[unlikely]]
          return raiseException("java/lang/ArrayIndexOutOfBoundsException");

        uint32_t destination = static_cast<uint32_t>(offset);
        const uint16_t* source = image.pixels + static_cast<uint32_t>(y) * image.width + x;
        for (int32_t row = 0; row < height; ++row)
        {
          for (int32_t col = 0; col < width; ++col)
          {
            const uint16_t color = source[col];
            if (!image.opaque && color == COLOR_TRANSPARENT)
            {
              pixels[destination + col] = 0;
              continue;
            }

            const uint32_t red = (color >> 11) & 31;
            const uint32_t green = (color >> 5) & 63;
            const uint32_t blue = color & 31;
            pixels[destination + col] = 0xff000000u | ((red << 3 | red >> 2) << 16) |
                ((green << 2 | green >> 4) << 8) | (blue << 3 | blue >> 2);
          }
          if (row + 1 < height)
          {
            source += image.width;
            destination += static_cast<uint32_t>(scan);
          }
        }
        _top -= 8;
        return true;
      }

      if (opcode != 0xb6 || end[-1].kind != Kind::IMAGE) [[unlikely]]
        return false;

      if (signature == "()I" && (name == "getWidth" || name == "getHeight"))
      {
        const ImageData image = _heap.image(end[-1]);
        end[-1] = {name == "getWidth" ? image.width : image.height, Kind::INT};
        return true;
      }
      if (name == "isMutable" && signature == "()Z")
      {
        end[-1] = {_heap.image(end[-1]).writable, Kind::INT};
        return true;
      }
      return false;
    }

    if (opcode == 0xb6 && (owner == STRING_CLASS || owner == OBJECT_CLASS))
    {
      if (available && end[-1].kind == Kind::STRING)
      {
        if (name == "toString" && signature == "()Ljava/lang/String;")
          return true;

        if (name == "intern" && signature == "()Ljava/lang/String;" && owner == STRING_CLASS)
        {
          const Slot interned = _heap.internString(end[-1]);
          if (interned.kind != Kind::STRING) [[unlikely]]
            return false;

          end[-1] = interned;
          return true;
        }

        if (name == "length" && signature == "()I" && owner == STRING_CLASS)
        {
          end[-1] = {static_cast<uint32_t>(_heap.stringValue(end[-1]).size()), Kind::INT};
          return true;
        }

        if (name == "isEmpty" && signature == "()Z" && owner == STRING_CLASS)
        {
          end[-1] = {_heap.stringValue(end[-1]).empty(), Kind::INT};
          return true;
        }

        if (name == "hashCode" && signature == "()I")
        {
          uint32_t hash = 0;
          for (const char16_t unit : _heap.stringValue(end[-1]))
            hash = hash * 31u + unit;

          end[-1] = {hash, Kind::INT};
          return true;
        }
      }

      if (available >= 2 && end[-2].kind == Kind::STRING)
      {
        if (name == "equals" && signature == "(Ljava/lang/Object;)Z" && end[-1].kind >= Kind::NIL)
        {
          const bool equal = end[-1].kind == Kind::STRING && _heap.stringValue(end[-2]) == _heap.stringValue(end[-1]);
          end[-2] = {equal, Kind::INT};
          --_top;
          return true;
        }

        if (owner == STRING_CLASS && name == "charAt" && signature == "(I)C" && end[-1].kind == Kind::INT)
        {
          const auto text = _heap.stringValue(end[-2]);
          if (end[-1].bits >= text.size()) [[unlikely]]
            return raiseException("java/lang/StringIndexOutOfBoundsException");

          end[-2] = {text[end[-1].bits], Kind::INT};
          --_top;
          return true;
        }
      }
    }

    if (owner == MEDIA_MANAGER && is_static && name == "getSupportedContentTypes" &&
        signature == "(Ljava/lang/String;)[Ljava/lang/String;")
    {
      if (!available || (end[-1].kind != Kind::NIL && end[-1].kind != Kind::STRING)) [[unlikely]]
        return false;

      const uint32_t count = end[-1].kind == Kind::NIL ? 5 : 0;
      Slot array = _heap.allocateSlots(nullptr, STRING_CLASS, count);
      if (array.kind == Kind::EMPTY)
      {
        collect();
        array = _heap.allocateSlots(nullptr, STRING_CLASS, count);
        if (array.kind == Kind::EMPTY) [[unlikely]]
        {
          log_e("JME: не вдалося створити список форматів аудіо, елементів=%u", count);
          _heap.logAllocationFailure(count, sizeof(Slot));
          return false;
        }
      }

      end[-1] = array;
      const char* const formats[] = {"audio/midi", "audio/x-midi", "audio/amr", "audio/wav", "audio/x-wav"};
      for (uint32_t i = 0; i < count; ++i)
      {
        const Slot value = decode(formats[i]);
        Slot store[] = {array, {i, Kind::INT}, value};
        if (value.kind != Kind::STRING || !_heap.access(0x53, store, 3)) [[unlikely]]
          return false;
      }
      return true;
    }

    if (owner == MEDIA_MANAGER && is_static && name == "playTone" && signature == "(III)V")
    {
      if (available < 3 || end[-3].kind != Kind::INT || end[-2].kind != Kind::INT || end[-1].kind != Kind::INT ||
          !playTone(end[-3].bits, end[-2].bits, end[-1].bits)) [[unlikely]]
        return false;

      _top -= 3;
      return true;
    }

    if (owner == MATH && is_static && name == "abs" && signature == "(I)I")
    {
      if (!available || end[-1].kind != Kind::INT) [[unlikely]]
        return false;

      if (end[-1].bits & 0x80000000u)
        end[-1].bits = 0u - end[-1].bits;
      return true;
    }

    if (owner == MATH && is_static && name == "abs" && signature == "(J)J")
    {
      if (available < 2 || !widePair(end - 2, 'J')) [[unlikely]]
        return false;

      if (end[-2].bits & 0x80000000u)
      {
        end[-1].bits = 0u - end[-1].bits;
        end[-2].bits = ~end[-2].bits + (end[-1].bits == 0);
      }
      return true;
    }

    if (owner == MATH && is_static && name == "sqrt" && signature == "(D)D")
    {
      if (available < 2 || !widePair(end - 2, 'D')) [[unlikely]]
        return false;

      uint32_t high = end[-2].bits;
      uint32_t low = end[-1].bits;
      const uint32_t exponent = (high >> 20) & 0x7ffu;
      if (exponent == 0x7ffu && ((high & 0xfffffu) || low))
        high |= 0x80000u;
      else if ((high & 0x80000000u) && ((high & 0x7fffffffu) || low))
      {
        high = 0x7ff80000u;
        low = 0;
      }
      else if (exponent != 0x7ffu && ((high & 0x7fffffffu) || low))
      {
        int32_t power = exponent ? static_cast<int32_t>(exponent) - 1023 : -1022;
        uint32_t mantissa = (high & 0xfffffu) | (exponent ? 0x100000u : 0);
        while (!(mantissa & 0x100000u))
        {
          mantissa = (mantissa << 1) | (low >> 31);
          low <<= 1;
          --power;
        }
        const uint32_t float_bits = 0x3f800000u | ((mantissa & 0xfffffu) << 3) | (low >> 29);
        float value;
        memcpy(&value, &float_bits, sizeof(value));
        if (power % 2 != 0)
        {
          value *= 2.0f;
          --power;
        }
        value = sqrtf(value);
        uint32_t result;
        memcpy(&result, &value, sizeof(result));
        const int32_t result_exponent = static_cast<int32_t>((result >> 23) & 0xffu) - 127 + power / 2 + 1023;
        high = (static_cast<uint32_t>(result_exponent) << 20) | ((result & 0x7fffffu) >> 3);
        low = (result & 7u) << 29;
      }
      end[-2].bits = high;
      end[-1].bits = low;
      return true;
    }

    if (owner == MATH && is_static && (name == "min" || name == "max") && signature == "(II)I")
    {
      if (available < 2 || end[-2].kind != Kind::INT || end[-1].kind != Kind::INT) [[unlikely]]
        return false;

      const int32_t a = end[-2].bits;
      const int32_t b = end[-1].bits;
      end[-2].bits = name == "min" ? std::min(a, b) : std::max(a, b);
      --_top;
      return true;
    }

    if (owner == MATH && is_static && (name == "min" || name == "max") && signature == "(JJ)J")
    {
      if (available < 4 || !widePair(end - 4, 'J') || !widePair(end - 2, 'J')) [[unlikely]]
        return false;

      const uint32_t a = end[-4].bits ^ 0x80000000u;
      const uint32_t b = end[-2].bits ^ 0x80000000u;
      const bool less = a < b || (a == b && end[-3].bits < end[-1].bits);
      if (name == "max" ? less : !less)
      {
        end[-4] = end[-2];
        end[-3] = end[-1];
      }
      _top -= 2;
      return true;
    }

    if (owner == STRING_CLASS && opcode == 0xb6 && name == "endsWith" && signature == "(Ljava/lang/String;)Z")
    {
      if (available < 2) [[unlikely]]
        return false;
      if (end[-2].kind == Kind::NIL || end[-1].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (end[-2].kind != Kind::STRING || end[-1].kind != Kind::STRING) [[unlikely]]
        return false;

      const auto text = _heap.stringValue(end[-2]);
      const auto suffix = _heap.stringValue(end[-1]);
      end[-2] = {text.size() >= suffix.size() && text.substr(text.size() - suffix.size()) == suffix, Kind::INT};
      --_top;
      return true;
    }

    if (owner == SYSTEM_CLASS && is_static)
    {
      if (name == "getProperty" && signature == "(Ljava/lang/String;)Ljava/lang/String;")
      {
        if (!available || end[-1].kind != Kind::STRING) [[unlikely]]
          return false;

        const auto key = _heap.stringValue(end[-1]);
        if (key.empty()) [[unlikely]]
          return false;

        if (key == u"microedition.locale")
          end[-1] = decode("uk-UA");
        else if (key == u"microedition.encoding")
          end[-1] = decode(_windows_1251 ? "windows-1251" : "UTF-8");
        else if (key == u"microedition.platform")
          end[-1] = decode("Pixeler");
        else if (key == u"microedition.profiles")
          end[-1] = decode("MIDP-2.0");
        else if (key == u"microedition.configuration")
          end[-1] = decode("CLDC-1.1");
        else
          end[-1] = {0, Kind::NIL};

        return end[-1].kind != Kind::EMPTY;
      }

      if (name == "currentTimeMillis" && signature == "()J")
      {
        timeval time{};
        if (_top + 2 > frame.limit || gettimeofday(&time, nullptr) != 0) [[unlikely]]
          return false;

        setLong(end, static_cast<uint64_t>(time.tv_sec) * 1000 + time.tv_usec / 1000);
        _top += 2;
        return true;
      }

      if (name == "gc" && signature == "()V")
      {
        collect();
        return true;
      }

      if (name != "arraycopy" || signature != "(Ljava/lang/Object;ILjava/lang/Object;II)V" ||
          available < 5 || end[-4].kind != Kind::INT || end[-2].kind != Kind::INT || end[-1].kind != Kind::INT) [[unlikely]]
        return false;

      if (!_heap.copy(end[-5], end[-4].bits, end[-3], end[-2].bits, end[-1].bits)) [[unlikely]]
        return false;

      _top -= 5;
      return true;
    }

    if (owner == DISPLAY_CLASS && is_static && name == "getDisplay" &&
        signature == "(Ljavax/microedition/midlet/MIDlet;)Ljavax/microedition/lcdui/Display;")
    {
      if (!available || !instanceOf(end[-1], MIDLET)) [[unlikely]]
        return false;

      end[-1] = {0, Kind::DEVICE};
      return true;
    }

    if (owner == DISPLAY_CLASS && opcode == 0xb6 && name == "numAlphaLevels" && signature == "()I")
    {
      if (!available) [[unlikely]]
        return false;
      if (end[-1].kind == Kind::NIL) [[unlikely]]
        return raiseException(NULL_POINTER);
      if (end[-1].kind != Kind::DEVICE || end[-1].bits != 0) [[unlikely]]
        return false;

      end[-1] = {2, Kind::INT};
      return true;
    }

    if (owner == DISPLAY_CLASS && opcode == 0xb6 && name == "getCurrent" &&
        signature == "()Ljavax/microedition/lcdui/Displayable;")
    {
      if (!available) [[unlikely]]
        return false;
      if (end[-1].kind == Kind::NIL) [[unlikely]]
        return raiseException(NULL_POINTER);
      if (end[-1].kind != Kind::DEVICE || end[-1].bits != 0) [[unlikely]]
        return false;

      end[-1] = _current.kind == Kind::OBJECT ? _current : Slot{0, Kind::NIL};
      return true;
    }

    if (owner == DISPLAY_CLASS && opcode == 0xb6 && name == "callSerially" && signature == "(Ljava/lang/Runnable;)V")
    {
      if (available < 2) [[unlikely]]
        return false;
      if (end[-2].kind == Kind::NIL || end[-1].kind == Kind::NIL) [[unlikely]]
        return raiseException(NULL_POINTER);
      if (end[-2].kind != Kind::DEVICE || end[-2].bits != 0 || !instanceOf(end[-1], RUNNABLE)) [[unlikely]]
        return false;

      _serial_calls.push_back({end[-1], _current.kind == Kind::OBJECT && !_dirty.empty()});
      _top -= 2;
      return true;
    }

    if (owner == DISPLAY_CLASS && opcode == 0xb6 && (name == "vibrate" || name == "flashBacklight") && signature == "(I)Z")
    {
      if (available < 2 || end[-1].kind != Kind::INT) [[unlikely]]
        return false;
      if (end[-2].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (end[-2].kind != Kind::DEVICE) [[unlikely]]
        return false;
      if (static_cast<int32_t>(end[-1].bits) < 0)
        return raiseException("java/lang/IllegalArgumentException");

      end[-2] = {0, Kind::INT};
      --_top;
      return true;
    }

    if (owner == DISPLAY_CLASS && opcode == 0xb6 && name == "setCurrent" &&
        signature == "(Ljavax/microedition/lcdui/Displayable;)V")
    {
      if (available < 2) [[unlikely]]
        return false;
      if (end[-2].kind == Kind::NIL) [[unlikely]]
        return raiseException(NULL_POINTER);
      if (end[-2].kind != Kind::DEVICE || end[-2].bits != 0) [[unlikely]]
        return false;
      if (end[-1].kind == Kind::NIL)
      {
        _top -= 2;
        return true;
      }
      if (!instanceOf(end[-1], CANVAS)) [[unlikely]]
      {
        log_e("JME: Display.setCurrent: підтримуються лише Canvas і GameCanvas");
        return false;
      }

      if (_current.kind != Kind::OBJECT || _current.bits != end[-1].bits)
      {
        _held = _pressed = _delivered = _repeat = _latched = _command_keys = 0;
        _event_count = 0;
        _captured = false;
        _current = end[-1];
        _dirty = canvasRegion(nullptr);
        _initial_repaint = true;
      }

      _top -= 2;
      return true;
    }

    if (opcode == 0xb7 && owner == GAME_CANVAS && name == "<init>" && signature == "(Z)V")
    {
      if (available < 2 || frame.name != "<init>" || frame.owner->getParent() != GAME_CANVAS ||
          !instanceOf(end[-2], GAME_CANVAS) || end[-1].kind != Kind::INT) [[unlikely]]
        return false;

      Slot* suppress = _heap.field(end[-2], 0);
      Slot* buffer = _heap.field(end[-2], 1);
      if (!suppress || !buffer || buffer->kind != Kind::EMPTY) [[unlikely]]
        return false;

      *buffer = createImage(_width, _height, true);
      if (buffer->kind == Kind::EMPTY) [[unlikely]]
        return false;

      *suppress = end[-1];
      _top -= 2;
      return true;
    }

    if (opcode == 0xb6 && (name == "flushGraphics" || name == "repaint") &&
        (signature == "()V" || signature == "(IIII)V"))
    {
      const uint16_t count = signature == "()V" ? 0 : 4;
      if (available <= count) [[unlikely]]
        return false;

      const Slot* args = end - count;
      const Slot canvas = args[-1];
      if (!instanceOf(canvas, name == "flushGraphics" ? GAME_CANVAS : CANVAS) || !instanceOf(canvas, owner)) [[unlikely]]
        return false;

      for (uint16_t i = 0; i < count; ++i)
        if (args[i].kind != Kind::INT) [[unlikely]]
          return false;

      _top -= count + 1;
      if (_current.kind != Kind::OBJECT || canvas.bits != _current.bits)
        return true;

      const ClipRect region = canvasRegion(count ? args : nullptr);
      if (region.empty())
        return true;

      if (_frame_delay_ms && _stage != Stage::STOP)
      {
        _now += static_cast<uint32_t>(millis()) - static_cast<uint32_t>(_now);
        _pace_until = _now + _frame_delay_ms;
        if ((!_paint_depth || _paint_owner != _active) &&
            std::none_of(_monitors.begin(), _monitors.end(), [&](const Monitor& monitor)
                         { return monitor.owner == _active; }))
          _yielded = true;
      }

      if (name == "flushGraphics")
      {
        if (_initial_repaint)
        {
          _dirty = {};
          _initial_repaint = false;
        }
        return flushCanvas(canvas, region);
      }

      _initial_repaint = false;
      if (_dirty.empty())
      {
        _dirty = region;
      }
      else
      {
        _dirty.left = std::min(_dirty.left, region.left);
        _dirty.top = std::min(_dirty.top, region.top);
        _dirty.right = std::max(_dirty.right, region.right);
        _dirty.bottom = std::max(_dirty.bottom, region.bottom);
      }
      return true;
    }

    if (opcode == 0xb6 && name == "isShown" && signature == "()Z" && available)
    {
      if (end[-1].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (instanceOf(end[-1], DISPLAYABLE) && instanceOf(end[-1], owner))
      {
        MethodCode code;
        const ClassFile* declaring = lookup(_heap.classOf(end[-1]), name, signature, code);
        if (declaring)
          return !(code.access & 8) && enter(*declaring, name, code, 1, "Z");

        end[-1] = {_current.kind == Kind::OBJECT && _current.bits == end[-1].bits, Kind::INT};
        return true;
      }
    }

    if (opcode == 0xb6 && name == "getKeyStates" && signature == "()I" && available &&
        instanceOf(end[-1], GAME_CANVAS) && instanceOf(end[-1], owner))
    {
      uint32_t actions = 0;
      if (_current.kind == Kind::OBJECT && _current.bits == end[-1].bits)
      {
        for (uint32_t i = 1; i < std::size(GAME_ACTIONS); ++i)
          if ((_held | _latched) & (1u << i))
            actions |= 1u << GAME_ACTIONS[i];

        _latched = 0;
      }
      end[-1] = {actions, Kind::INT};
      return true;
    }

    if (opcode == 0xb7 && name == "<init>" && signature == "()V" &&
        (owner == MIDLET || owner == CANVAS || owner == OBJECT_CLASS))
    {
      if (!available || !instanceOf(end[-1], owner)) [[unlikely]]
        return false;

      const LoadedClass* type = end[-1].kind == Kind::OBJECT ? _heap.classOf(end[-1]) : nullptr;
      const bool direct_object = owner == OBJECT_CLASS && type && type->name == OBJECT_CLASS;
      if (!direct_object && (frame.name != "<init>" || frame.owner->getParent() != owner)) [[unlikely]]
        return false;

      --_top;
      return true;
    }

    if (opcode == 0xb7 && (owner == CANVAS || owner == GAME_CANVAS) && signature == "(II)V" &&
        (name == "pointerPressed" || name == "pointerDragged" || name == "pointerReleased"))
    {
      if (available < 3 || !instanceOf(end[-3], owner) || end[-2].kind != Kind::INT || end[-1].kind != Kind::INT) [[unlikely]]
        return false;

      _top -= 3;
      return true;
    }

    if (available >= 2 && end[-1].kind == Kind::INT &&
        ((opcode == 0xb6 && name == "setFullScreenMode" && signature == "(Z)V") ||
         (opcode == 0xb7 && (owner == CANVAS || owner == GAME_CANVAS) && signature == "(I)V" &&
          (name == "keyPressed" || name == "keyReleased" || name == "keyRepeated")) ||
         ((opcode == 0xb6 || (opcode == 0xb7 && (owner == CANVAS || owner == GAME_CANVAS))) &&
          ((name == "getKeyName" && signature == "(I)Ljava/lang/String;") ||
           (signature == "(I)I" && (name == "getGameAction" || name == "getKeyCode"))))) &&
        instanceOf(end[-2], CANVAS) && instanceOf(end[-2], owner))
    {
      const bool canvas_method = opcode == 0xb6 ||
          (opcode == 0xb7 && (owner == CANVAS || owner == GAME_CANVAS));
      if (opcode == 0xb6 && name == "setFullScreenMode" && signature == "(Z)V")
      {
        Slot* mode = _heap.field(end[-2], instanceOf(end[-2], GAME_CANVAS) ? 4 : 2);
        if (!mode) [[unlikely]]
          return false;

        *mode = end[-1];
        if (_current.kind == Kind::OBJECT && _current.bits == end[-2].bits)
          _dirty = canvasRegion(nullptr);

        _top -= 2;
        return true;
      }

      if (opcode == 0xb7 && (owner == CANVAS || owner == GAME_CANVAS) && signature == "(I)V" &&
          (name == "keyPressed" || name == "keyReleased" || name == "keyRepeated"))
      {
        _top -= 2;
        return true;
      }

      if (canvas_method && name == "getKeyName" && signature == "(I)Ljava/lang/String;")
      {
        const int32_t key = end[-1].bits;
        if (key == -6 || key == -7)
        {
          end[-2] = decode(key == -6 ? "Soft 1" : "Soft 2");
        }
        else if ((key >= '0' && key <= '9') || key == '*' || key == '#')
        {
          const char symbol = key;
          end[-2] = decode({&symbol, 1});
        }
        else
        {
          return raiseException("java/lang/IllegalArgumentException");
        }

        --_top;
        return end[-2].kind == Kind::STRING;
      }

      if (canvas_method && signature == "(I)I" && (name == "getGameAction" || name == "getKeyCode"))
      {
        const uint32_t arg = end[-1].bits;
        uint32_t result = 0;
        if (name == "getGameAction")
        {
          if (arg >= '0' && arg <= '9')
            result = GAME_ACTIONS[arg - '0'];
        }
        else
        {
          const auto digit = std::find(std::begin(GAME_ACTIONS), std::end(GAME_ACTIONS), arg);
          if (!arg || digit == std::end(GAME_ACTIONS)) [[unlikely]]
            return raiseException("java/lang/IllegalArgumentException");

          result = '0' + (digit - GAME_ACTIONS);
        }
        end[-2] = {result, Kind::INT};
        --_top;
        return true;
      }
    }

    if (opcode == 0xb6 && available && signature == "()Z" &&
        (name == "hasRepeatEvents" || name == "hasPointerEvents" || name == "hasPointerMotionEvents") &&
        instanceOf(end[-1], CANVAS) && instanceOf(end[-1], owner))
    {
#ifdef TOUCHSCREEN_SUPPORT
      end[-1] = {1, Kind::INT};
#else
      end[-1] = {name == "hasRepeatEvents", Kind::INT};
#endif
      return true;
    }

    if (opcode == 0xb6 && available && name == "serviceRepaints" && signature == "()V" &&
        instanceOf(end[-1], CANVAS) && instanceOf(end[-1], owner))
    {
      if (_current.kind == Kind::OBJECT && _current.bits == end[-1].bits &&
          _paint_depth && _paint_owner != _active)
      {
        frame.pc = frame.instruction;
        _wake = _now + 1;
        _yielded = true;
        return true;
      }
      --_top;
      return _current.kind != Kind::OBJECT || _current.bits != end[-1].bits || paint();
    }

    if (opcode == 0xb6 && available && signature == "()I" && (name == "getWidth" || name == "getHeight") &&
        instanceOf(end[-1], CANVAS) && instanceOf(end[-1], owner))
    {
      end[-1] = {name == "getWidth" ? _width : canvasHeight(end[-1]), Kind::INT};
      return true;
    }

    if (owner == GRAPHICS && opcode == 0xb6 && name != "getFont" && name != "setFont" &&
        name != "drawString" && name != "drawSubstring" && name != "drawChar" && name != "drawChars")
      return draw(method, available);

    if (name == "<clinit>" || signature.front() != '(' ||
        (name == "<init>" && (opcode != 0xb7 || signature.back() != 'V'))) [[unlikely]]
      return false;

    const uintptr_t signature_hash = reinterpret_cast<uintptr_t>(signature.data()) >> 2;
    SignatureCache& cached_signature = _signature_cache[signature_hash & (std::size(_signature_cache) - 1)];
    uint16_t args = !is_static;
    std::string_view result;
    if (cached_signature.signature.data() == signature.data() && cached_signature.signature.size() == signature.size())
    {
      args += cached_signature.arguments;
      result = cached_signature.result;
    }
    else
    {
      auto remaining = signature.substr(1);
      uint16_t arguments = 0;
      while (!remaining.empty() && remaining.front() != ')')
      {
        const auto type = takeType(remaining);
        if (type.empty()) [[unlikely]]
          return false;

        arguments += wide(type) ? 2 : 1;
        if (arguments > 255) [[unlikely]]
          return false;
      }
      if (remaining.empty()) [[unlikely]]
        return false;

      result = remaining.substr(1);
      remaining = result;
      if (result != "V" && (takeType(remaining).empty() || !remaining.empty())) [[unlikely]]
        return false;

      cached_signature = {signature, result, arguments};
      args += arguments;
    }
    if (args > 255 || args > available) [[unlikely]]
      return false;

    const Slot* values = end - args;
    if (!is_static && values->kind == Kind::NIL)
    {
      if (owner == GRAPHICS && name == "setFont") [[unlikely]]
        log_e("JME: Graphics.setFont: графічний контекст дорівнює null");
      return raiseException(NULL_POINTER);
    }

    if (!is_static && !instanceOf(*values, owner)) [[unlikely]]
    {
      if (owner == GRAPHICS && name == "setFont")
        log_e("JME: Graphics.setFont: некоректний графічний контекст, тип=%u", static_cast<unsigned>(values[0].kind));
      return false;
    }
    if (opcode == 0xb9 && (frame.code.bytes[frame.pc - 2] != args || frame.code.bytes[frame.pc - 1])) [[unlikely]]
      return false;

    auto remaining = signature.substr(1);
    for (uint16_t i = !is_static; i < args;)
    {
      const auto type = takeType(remaining);
      if (wide(type) ? !widePair(values + i, type.front()) : !accepts(values[i], type)) [[unlikely]]
      {
        if (owner == GRAPHICS && name == "setFont")
          log_e("JME: Graphics.setFont: некоректний тип шрифту, тип=%u", static_cast<unsigned>(values[i].kind));
        return false;
      }

      i += wide(type) ? 2 : 1;
    }

    if (is_static && owner == RUNTIME && name == "getRuntime" && signature == "()Ljava/lang/Runtime;")
    {
      if (_top >= frame.limit) [[unlikely]]
        return false;
      if (_runtime.kind != Kind::OBJECT)
      {
        LoadedClass* type = resolve(RUNTIME);
        if (!type) [[unlikely]]
          return false;
        _runtime = createObject(*type);
        if (_runtime.kind != Kind::OBJECT) [[unlikely]]
          return raiseException("java/lang/OutOfMemoryError");
      }
      _slots[_top++] = _runtime;
      return true;
    }

    if (!is_static && owner == RUNTIME)
    {
      if ((name == "totalMemory" || name == "freeMemory") && signature == "()J")
      {
        if (_top + 1 > frame.limit) [[unlikely]]
          return false;
        const uint32_t bytes = name == "totalMemory" ? _heap.getLimitBytes() : _heap.getFreeBytes();
        setLong(_slots.get() + _top - 1, bytes);
        ++_top;
        return true;
      }
      if (name == "gc" && signature == "()V")
      {
        collect();
        _top -= args;
        return true;
      }
    }

    if (opcode == 0xb7 && owner == FULL_CANVAS && name == "<init>" && signature == "()V")
    {
      if (frame.name != "<init>" || frame.owner->getParent() != FULL_CANVAS) [[unlikely]]
        return false;
      *_heap.field(values[0], 2) = {1, Kind::INT};
      _top -= args;
      return true;
    }

    if (owner.size() > 23 && owner.substr(0, 23) == "javax/microedition/m3g/")
    {
      bool handled = false;
      const bool ok = m3gOp(opcode, method, values, args, handled);
      if (handled)
        return ok;
    }

    if (is_static && owner == GRAPHICS_3D && name == "getInstance" &&
        signature == "()Ljavax/microedition/m3g/Graphics3D;")
    {
      if (_top >= frame.limit) [[unlikely]]
        return false;
      if (_graphics3d.kind != Kind::OBJECT)
      {
        LoadedClass* type = resolve(GRAPHICS_3D);
        if (!type) [[unlikely]]
          return false;
        _graphics3d = createObject(*type);
        if (_graphics3d.kind != Kind::OBJECT) [[unlikely]]
          return raiseException("java/lang/OutOfMemoryError");
        Slot* fields = _heap.field(_graphics3d, 0);
        if (!fields) [[unlikely]]
          return false;
        fields[0] = {0, Kind::NIL};
        fields[1] = {0, Kind::NIL};
        fields[2] = {0, Kind::NIL};
        fields[3] = {0, Kind::INT};
        fields[4] = {0, Kind::INT};
        fields[5] = {_width, Kind::INT};
        fields[6] = {_height, Kind::INT};
        fields[7] = {1, Kind::INT};
        fields[8] = {0, Kind::INT};
        fields[9] = {0, Kind::INT};
        fields[10] = {0x3f800000u, Kind::INT};
      }
      _slots[_top++] = _graphics3d;
      return true;
    }

    if (!is_static && owner == GRAPHICS_3D)
    {
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (name == "resetLights" && signature == "()V")
      {
        _m3g_lights.clear();
        _top -= args;
        return true;
      }

      if (name == "addLight" && signature == "(Ljavax/microedition/m3g/Light;Ljavax/microedition/m3g/Transform;)I")
      {
        if (values[1].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        if (!instanceOf(values[1], LIGHT_3D) ||
            (values[2].kind != Kind::NIL && !instanceOf(values[2], TRANSFORM_3D))) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        Slot copy{0, Kind::NIL};
        if (values[2].kind != Kind::NIL)
        {
          LoadedClass* transform_type = resolve(TRANSFORM_3D);
          if (!transform_type) [[unlikely]]
            return false;
          copy = createObject(*transform_type);
          if (copy.kind != Kind::OBJECT) [[unlikely]]
            return raiseException("java/lang/OutOfMemoryError");
          const Slot* src = _heap.field(values[2], 0);
          Slot* dst = _heap.field(copy, 0);
          if (!src || !dst) [[unlikely]]
            return false;
          std::copy_n(src, 16, dst);
        }
        const uint32_t idx = static_cast<uint32_t>(_m3g_lights.size());
        _m3g_lights.push_back({values[1], copy});
        _slots[_top - args] = {idx, Kind::INT};
        _top -= args - 1;
        return true;
      }

      if (name == "setLight" && signature == "(ILjavax/microedition/m3g/Light;Ljavax/microedition/m3g/Transform;)V")
      {
        const uint32_t idx = values[1].bits;
        if (idx >= _m3g_lights.size()) [[unlikely]]
          return raiseException("java/lang/IndexOutOfBoundsException");
        if ((values[2].kind != Kind::NIL && !instanceOf(values[2], LIGHT_3D)) ||
            (values[3].kind != Kind::NIL && !instanceOf(values[3], TRANSFORM_3D))) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        if (values[2].kind != Kind::NIL && values[3].kind != Kind::NIL)
        {
          if (_m3g_lights[idx].transform.kind != Kind::OBJECT)
          {
            LoadedClass* transform_type = resolve(TRANSFORM_3D);
            if (!transform_type) [[unlikely]]
              return false;
            const Slot copy = createObject(*transform_type);
            if (copy.kind != Kind::OBJECT) [[unlikely]]
              return raiseException("java/lang/OutOfMemoryError");
            _m3g_lights[idx].transform = copy;
          }
          const Slot* src = _heap.field(values[3], 0);
          Slot* dst = _heap.field(_m3g_lights[idx].transform, 0);
          if (!src || !dst) [[unlikely]]
            return false;
          std::copy_n(src, 16, dst);
        }
        else
        {
          _m3g_lights[idx].transform = {0, Kind::NIL};
        }
        _m3g_lights[idx].light = values[2];
        _top -= args;
        return true;
      }

      if (name == "getLightCount" && signature == "()I")
      {
        _slots[_top - 1] = {static_cast<uint32_t>(_m3g_lights.size()), Kind::INT};
        return true;
      }

      if (name == "getLight" && signature == "(ILjavax/microedition/m3g/Transform;)Ljavax/microedition/m3g/Light;")
      {
        const uint32_t idx = values[1].bits;
        if (idx >= _m3g_lights.size()) [[unlikely]]
          return raiseException("java/lang/IndexOutOfBoundsException");
        if (values[2].kind != Kind::NIL && !instanceOf(values[2], TRANSFORM_3D)) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        const M3gLight& entry = _m3g_lights[idx];
        if (values[2].kind != Kind::NIL && entry.light.kind != Kind::NIL)
        {
          Slot* dst = _heap.field(values[2], 0);
          if (!dst) [[unlikely]]
            return false;
          if (entry.transform.kind == Kind::OBJECT)
          {
            const Slot* src = _heap.field(entry.transform, 0);
            if (!src) [[unlikely]]
              return false;
            std::copy_n(src, 16, dst);
          }
          else
          {
            for (uint8_t i = 0; i < 16; ++i)
              dst[i] = {i % 5 ? 0u : 0x3f800000u, Kind::INT};
          }
        }
        _slots[_top - args] = entry.light;
        _top -= args - 1;
        return true;
      }

      if (name == "setViewport" && signature == "(IIII)V")
      {
        const int32_t vw = static_cast<int32_t>(values[3].bits);
        const int32_t vh = static_cast<int32_t>(values[4].bits);
        if (vw <= 0 || vh <= 0 || vw > 1024 || vh > 1024) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");
        std::copy_n(values + 1, 4, fields + 3);
        _top -= args;
        return true;
      }

      if (signature == "()I" && (name == "getViewportX" || name == "getViewportY" || name == "getViewportWidth" || name == "getViewportHeight"))
      {
        const uint8_t idx = name == "getViewportX" ? 3 : name == "getViewportY" ? 4 :
            name == "getViewportWidth"                                          ? 5 :
                                                                                  6;
        _slots[_top - 1] = fields[idx];
        return true;
      }

      if (name == "setDepthRange" && signature == "(FF)V")
      {
        float near_val = 0.0f;
        float far_val = 1.0f;
        std::memcpy(&near_val, &values[1].bits, sizeof(float));
        std::memcpy(&far_val, &values[2].bits, sizeof(float));
        if (near_val < 0.0f || near_val > 1.0f || far_val < 0.0f || far_val > 1.0f) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");
        fields[9] = values[1];
        fields[10] = values[2];
        _top -= args;
        return true;
      }

      if ((name == "getDepthRangeNear" || name == "getDepthRangeFar") && signature == "()F")
      {
        _slots[_top - 1] = fields[name == "getDepthRangeNear" ? 9 : 10];
        return true;
      }

      if (name == "getHints" && signature == "()I")
      {
        _slots[_top - 1] = fields[8];
        return true;
      }

      if (name == "isDepthBufferEnabled" && signature == "()Z")
      {
        _slots[_top - 1] = fields[7];
        return true;
      }

      if (name == "bindTarget" && (signature == "(Ljava/lang/Object;)V" || signature == "(Ljava/lang/Object;ZI)V"))
      {
        if (values[1].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        if (fields[2].kind != Kind::NIL) [[unlikely]]
          return raiseException("java/lang/IllegalStateException");
        if (values[1].kind != Kind::PEN && !instanceOf(values[1], IMAGE_2D)) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        fields[2] = values[1];
        if (args == 4)
        {
          fields[7] = {static_cast<uint32_t>(values[2].bits != 0), Kind::INT};
          fields[8] = values[3];
        }
        else
        {
          fields[7] = {1, Kind::INT};
          fields[8] = {0, Kind::INT};
        }
        _top -= args;
        return true;
      }

      if (name == "releaseTarget" && signature == "()V")
      {
        fields[2] = {0, Kind::NIL};
        _top -= args;
        return true;
      }

      if (name == "getTarget" && signature == "()Ljava/lang/Object;")
      {
        _slots[_top - 1] = fields[2];
        return true;
      }

      if (name == "clear" && signature == "(Ljavax/microedition/m3g/Background;)V")
      {
        if (fields[2].kind == Kind::NIL) [[unlikely]]
          return raiseException("java/lang/IllegalStateException");
        if (values[1].kind != Kind::NIL && !instanceOf(values[1], BACKGROUND_3D)) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        bool clear_color = true;
        uint32_t rgb = 0;
        if (values[1].kind != Kind::NIL)
        {
          const Slot* bg = _heap.field(values[1], 0);
          if (bg)
          {
            rgb = bg[0].bits & 0xffffffu;
            clear_color = bg[1].bits != 0;
          }
        }
        if (clear_color && fields[2].kind == Kind::PEN)
        {
          GraphicsState* state = fields[2].bits == UINT32_MAX ? &_screen : _heap.graphics(fields[2]);
          if (state)
          {
            const uint32_t saved_rgb = state->rgb;
            const uint8_t saved_alpha = state->alpha;
            const int32_t vx = static_cast<int32_t>(fields[3].bits);
            const int32_t vy = static_cast<int32_t>(fields[4].bits);
            const int32_t vw = static_cast<int32_t>(fields[5].bits);
            const int32_t vh = static_cast<int32_t>(fields[6].bits);
            state->rgb = rgb;
            state->alpha = 255;
            const Slot fill_args[5] = {
                fields[2], {static_cast<uint32_t>(vx - state->translate_x), Kind::INT},
                {static_cast<uint32_t>(vy - state->translate_y), Kind::INT},
                {static_cast<uint32_t>(vw), Kind::INT}, {static_cast<uint32_t>(vh), Kind::INT}};
            if (_top + 5 <= frame.limit)
            {
              std::copy_n(fill_args, 5, _slots.get() + _top);
              _top += 5;
              drawOp(GraphicsOp::FILL_RECT, 5);
            }
            state->rgb = saved_rgb;
            state->alpha = saved_alpha;
          }
        }
        _top -= args;
        return true;
      }

      if (name == "setCamera" && signature == "(Ljavax/microedition/m3g/Camera;Ljavax/microedition/m3g/Transform;)V")
      {
        if ((values[1].kind != Kind::NIL && !instanceOf(values[1], CAMERA_3D)) ||
            (values[2].kind != Kind::NIL && !instanceOf(values[2], TRANSFORM_3D))) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        if (values[1].kind != Kind::NIL && values[2].kind != Kind::NIL)
        {
          if (fields[1].kind != Kind::OBJECT)
          {
            LoadedClass* transform_type = resolve(TRANSFORM_3D);
            if (!transform_type) [[unlikely]]
              return false;
            const Slot copy = createObject(*transform_type);
            if (copy.kind != Kind::OBJECT) [[unlikely]]
              return raiseException("java/lang/OutOfMemoryError");
            fields = _heap.field(values[0], 0);
            if (!fields) [[unlikely]]
              return false;
            fields[1] = copy;
          }
          const Slot* src = _heap.field(values[2], 0);
          Slot* dst = _heap.field(fields[1], 0);
          if (!src || !dst) [[unlikely]]
            return false;
          std::copy_n(src, 16, dst);
        }
        else
        {
          fields[1] = {0, Kind::NIL};
        }
        fields[0] = values[1];
        _top -= args;
        return true;
      }

      if (name == "getCamera" && signature == "(Ljavax/microedition/m3g/Transform;)Ljavax/microedition/m3g/Camera;")
      {
        if (values[1].kind != Kind::NIL && !instanceOf(values[1], TRANSFORM_3D)) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        if (values[1].kind != Kind::NIL && fields[0].kind != Kind::NIL)
        {
          Slot* dst = _heap.field(values[1], 0);
          if (!dst) [[unlikely]]
            return false;
          if (fields[1].kind == Kind::OBJECT)
          {
            const Slot* src = _heap.field(fields[1], 0);
            if (!src) [[unlikely]]
              return false;
            std::copy_n(src, 16, dst);
          }
          else
          {
            for (uint8_t i = 0; i < 16; ++i)
              dst[i] = {i % 5 ? 0u : 0x3f800000u, Kind::INT};
          }
        }
        _slots[_top - args] = fields[0];
        _top -= args - 1;
        return true;
      }
      return false;
    }

    if (!is_static && owner == IMAGE_2D)
    {
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "(ILjava/lang/Object;)V")
      {
        const uint32_t format = values[1].bits;
        if (values[2].kind == Kind::NIL) [[unlikely]]
          return raiseException(NULL_POINTER);
        if (format < 96 || format > IMAGE_2D_RGBA || values[2].kind != Kind::IMAGE) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");
        if (format != IMAGE_2D_RGB && format != IMAGE_2D_RGBA) [[unlikely]]
        {
          log_e("JME: Image2D: формат %u ще не підтримується", static_cast<unsigned>(format));
          return false;
        }

        const ImageData source = _heap.image(values[2]);
        if (!source.pixels) [[unlikely]]
          return false;

        const Slot image = createImage(source.width, source.height, false, format == IMAGE_2D_RGB);
        if (image.kind != Kind::IMAGE) [[unlikely]]
          return raiseException("java/lang/OutOfMemoryError");

        uint16_t* pixels = _heap.image(image).pixels;
        const uint32_t count = static_cast<uint32_t>(source.width) * source.height;
        for (uint32_t i = 0; i < count; ++i)
        {
          const uint16_t color = source.pixels[i];
          if (!source.opaque && color == COLOR_TRANSPARENT)
            pixels[i] = format == IMAGE_2D_RGBA ? COLOR_TRANSPARENT : 0;
          else
            pixels[i] = format == IMAGE_2D_RGBA && color == COLOR_TRANSPARENT ? color ^ 1 : color;
        }
        fields[0] = {format, Kind::INT};
        fields[1] = image;
        _top -= args;
        return true;
      }
      if (name == "getFormat" && signature == "()I")
      {
        _slots[_top - 1] = fields[0];
        return true;
      }
      if ((name == "getWidth" || name == "getHeight") && signature == "()I")
      {
        const ImageData image = _heap.image(fields[1]);
        if (!image.pixels) [[unlikely]]
          return false;

        _slots[_top - 1] = {name == "getWidth" ? image.width : image.height, Kind::INT};
        return true;
      }
      if (name == "isMutable" && signature == "()Z")
      {
        _slots[_top - 1] = {0, Kind::INT};
        return true;
      }
      return false;
    }

    if (!is_static && owner == BACKGROUND_3D)
    {
      Slot* fields = _heap.field(values[0], 0);
      if (!fields) [[unlikely]]
        return false;

      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        fields[0] = {0, Kind::INT};
        fields[1] = {1, Kind::INT};
        fields[2] = {1, Kind::INT};
        fields[3] = {0, Kind::NIL};
        fields[4] = {BACKGROUND_BORDER, Kind::INT};
        fields[5] = {BACKGROUND_BORDER, Kind::INT};
        for (uint8_t i = 6; i < 10; ++i)
          fields[i] = {0, Kind::INT};
        _top -= args;
        return true;
      }
      if ((name == "setColor" && signature == "(I)V") ||
          ((name == "setColorClearEnable" || name == "setDepthClearEnable") && signature == "(Z)V"))
      {
        const uint8_t index = name == "setColor" ? 0 : name == "setColorClearEnable" ? 1 :
                                                                                       2;
        fields[index] = {index ? static_cast<uint32_t>(values[1].bits != 0) : values[1].bits, Kind::INT};
        _top -= args;
        return true;
      }
      if ((name == "getColor" && signature == "()I") ||
          ((name == "isColorClearEnabled" || name == "isDepthClearEnabled") && signature == "()Z"))
      {
        const uint8_t index = name == "getColor" ? 0 : name == "isColorClearEnabled" ? 1 :
                                                                                       2;
        _slots[_top - 1] = fields[index];
        return true;
      }
      if (name == "setImageMode" && signature == "(II)V")
      {
        if ((values[1].bits != BACKGROUND_BORDER && values[1].bits != BACKGROUND_REPEAT) ||
            (values[2].bits != BACKGROUND_BORDER && values[2].bits != BACKGROUND_REPEAT)) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        fields[4] = values[1];
        fields[5] = values[2];
        _top -= args;
        return true;
      }
      if ((name == "getImageModeX" || name == "getImageModeY") && signature == "()I")
      {
        _slots[_top - 1] = fields[name == "getImageModeX" ? 4 : 5];
        return true;
      }
      if (name == "setCrop" && signature == "(IIII)V")
      {
        if (values[3].bits > INT32_MAX || values[4].bits > INT32_MAX) [[unlikely]]
          return raiseException("java/lang/IllegalArgumentException");

        std::copy_n(values + 1, 4, fields + 6);
        _top -= args;
        return true;
      }
      if (signature == "()I" &&
          (name == "getCropX" || name == "getCropY" || name == "getCropWidth" || name == "getCropHeight"))
      {
        const uint8_t index = name == "getCropX" ? 6 : name == "getCropY" ? 7 :
            name == "getCropWidth"                                        ? 8 :
                                                                            9;
        _slots[_top - 1] = fields[index];
        return true;
      }
      if (name == "getImage" && signature == "()Ljavax/microedition/m3g/Image2D;")
      {
        _slots[_top - 1] = fields[3];
        return true;
      }
      if (name == "setImage" && signature == "(Ljavax/microedition/m3g/Image2D;)V")
      {
        if (values[1].kind != Kind::NIL)
        {
          const Slot* image_fields = _heap.field(values[1], 0);
          if (!image_fields || image_fields[0].kind != Kind::INT) [[unlikely]]
            return false;
          if (image_fields[0].bits != IMAGE_2D_RGB && image_fields[0].bits != IMAGE_2D_RGBA) [[unlikely]]
            return raiseException("java/lang/IllegalArgumentException");

          const ImageData image = _heap.image(image_fields[1]);
          if (!image.pixels) [[unlikely]]
            return false;

          fields[6] = {0, Kind::INT};
          fields[7] = {0, Kind::INT};
          fields[8] = {image.width, Kind::INT};
          fields[9] = {image.height, Kind::INT};
        }

        fields[3] = values[1];
        _top -= args;
        return true;
      }
      return false;
    }

    if (!is_static && owner == TRANSFORM_3D)
    {
      Slot* fields = _heap.field(values[0], 0);
      if ((opcode == 0xb7 && name == "<init>" && signature == "()V") ||
          (name == "setIdentity" && signature == "()V"))
      {
        for (uint8_t i = 0; i < 16; ++i)
          fields[i] = {i % 5 ? 0u : 0x3f800000u, Kind::INT};
        _top -= args;
        return true;
      }
      if ((name == "postTranslate" || name == "postScale") && signature == "(FFF)V")
      {
        float vector[3];
        for (uint8_t i = 0; i < 3; ++i)
          std::memcpy(&vector[i], &values[i + 1].bits, sizeof(float));
        for (uint8_t row = 0; row < 4; ++row)
        {
          float current[4];
          for (uint8_t col = 0; col < 4; ++col)
            std::memcpy(&current[col], &fields[row * 4 + col].bits, sizeof(float));
          if (name == "postTranslate")
            current[3] += current[0] * vector[0] + current[1] * vector[1] + current[2] * vector[2];
          else
            for (uint8_t col = 0; col < 3; ++col)
              current[col] *= vector[col];
          for (uint8_t col = 0; col < 4; ++col)
            std::memcpy(&fields[row * 4 + col].bits, &current[col], sizeof(float));
        }
        _top -= args;
        return true;
      }
      if (name == "postRotate" && signature == "(FFFF)V")
      {
        float input[4];
        for (uint8_t i = 0; i < 4; ++i)
          std::memcpy(&input[i], &values[i + 1].bits, sizeof(float));
        if (input[0] != 0.0f)
        {
          const float length = sqrtf(input[1] * input[1] + input[2] * input[2] + input[3] * input[3]);
          if (length == 0.0f)
            return raiseException("java/lang/IllegalArgumentException");
          const float x = input[1] / length;
          const float y = input[2] / length;
          const float z = input[3] / length;
          const float angle = input[0] * RADIANS_PER_DEGREE_3D;
          const float c = cosf(angle);
          const float s = sinf(angle);
          const float t = 1.0f - c;
          const float rotation[9]{t * x * x + c, t * x * y - s * z, t * x * z + s * y,
                                  t * x * y + s * z, t * y * y + c, t * y * z - s * x,
                                  t * x * z - s * y, t * y * z + s * x, t * z * z + c};
          for (uint8_t row = 0; row < 4; ++row)
          {
            float current[3];
            for (uint8_t col = 0; col < 3; ++col)
              std::memcpy(&current[col], &fields[row * 4 + col].bits, sizeof(float));
            for (uint8_t col = 0; col < 3; ++col)
            {
              const float value = current[0] * rotation[col] + current[1] * rotation[3 + col] + current[2] * rotation[6 + col];
              std::memcpy(&fields[row * 4 + col].bits, &value, sizeof(float));
            }
          }
        }
        _top -= args;
        return true;
      }
    }

    if (!is_static && (owner == CAMERA_3D || owner == LIGHT_3D))
    {
      Slot* fields = _heap.field(values[0], 0);
      if (opcode == 0xb7 && name == "<init>" && signature == "()V")
      {
        if (owner == CAMERA_3D)
        {
          fields[0] = {48, Kind::INT};
          for (uint8_t i = 1; i < 5; ++i)
            fields[i] = {0, Kind::INT};
        }
        else
        {
          fields[0] = {0xffffff, Kind::INT};
          fields[1] = {0x3f800000, Kind::INT};
          fields[2] = {129, Kind::INT};
        }
        _top -= args;
        return true;
      }
      if (owner == CAMERA_3D && (name == "setParallel" || name == "setPerspective") && signature == "(FFFF)V")
      {
        float height;
        float aspect;
        float near_value;
        float far_value;
        std::memcpy(&height, &values[1].bits, sizeof(height));
        std::memcpy(&aspect, &values[2].bits, sizeof(aspect));
        std::memcpy(&near_value, &values[3].bits, sizeof(near_value));
        std::memcpy(&far_value, &values[4].bits, sizeof(far_value));
        const bool perspective = name == "setPerspective";
        if (height <= 0.0f || aspect <= 0.0f || (perspective && (height >= 180.0f || near_value <= 0.0f || far_value <= 0.0f)))
          return raiseException("java/lang/IllegalArgumentException");
        fields[0] = {perspective ? 50u : 49u, Kind::INT};
        std::copy_n(values + 1, 4, fields + 1);
        _top -= args;
        return true;
      }
      if (owner == LIGHT_3D)
      {
        if ((name == "setColor" && signature == "(I)V") || (name == "setIntensity" && signature == "(F)V") ||
            (name == "setMode" && signature == "(I)V"))
        {
          if (name == "setMode" && (values[1].bits < 128 || values[1].bits > 131))
            return raiseException("java/lang/IllegalArgumentException");
          const uint8_t index = name == "setColor" ? 0 : name == "setIntensity" ? 1 :
                                                                                  2;
          fields[index] = values[1];
          if (!index)
            fields[index].bits &= 0xffffff;
          _top -= args;
          return true;
        }
        if ((name == "getColor" && signature == "()I") || (name == "getIntensity" && signature == "()F") ||
            (name == "getMode" && signature == "()I"))
        {
          const uint8_t index = name == "getColor" ? 0 : name == "getIntensity" ? 1 :
                                                                                  2;
          _slots[_top - 1] = fields[index];
          return true;
        }
      }
    }

    if (is_static && owner == "javax/microedition/io/Connector" && name == "open" &&
        (signature == "(Ljava/lang/String;)Ljavax/microedition/io/Connection;" ||
         signature == "(Ljava/lang/String;I)Ljavax/microedition/io/Connection;" ||
         signature == "(Ljava/lang/String;IZ)Ljavax/microedition/io/Connection;"))
    {
      if (values[0].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (args > 1 && values[1].bits != 3)
        return raiseException("java/lang/IllegalArgumentException");
      return raiseException("javax/microedition/io/ConnectionNotFoundException");
    }

    if (is_static && owner == BLUETOOTH_LOCAL && name == "getProperty" &&
        signature == "(Ljava/lang/String;)Ljava/lang/String;")
    {
      if (values[0].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (_heap.stringValue(values[0]) == u"bluetooth.l2cap.receiveMTU.max")
      {
        _slots[_top - 1] = decode("512");
        return _slots[_top - 1].kind == Kind::STRING;
      }
      _slots[_top - 1] = {0, Kind::NIL};
      return true;
    }

    if (is_static && owner == BLUETOOTH_LOCAL && name == "getLocalDevice" &&
        signature == "()Ljavax/bluetooth/LocalDevice;")
    {
      if (_bluetooth_local.kind != Kind::OBJECT)
      {
        LoadedClass* local_type = resolve(BLUETOOTH_LOCAL);
        LoadedClass* agent_type = resolve(BLUETOOTH_AGENT);
        if (!local_type || !agent_type) [[unlikely]]
          return false;
        _bluetooth_local = createObject(*local_type);
        if (_bluetooth_local.kind != Kind::OBJECT) [[unlikely]]
          return false;
        Slot* agent = _heap.field(_bluetooth_local, 0);
        *agent = createObject(*agent_type);
        if (agent->kind != Kind::OBJECT) [[unlikely]]
          return false;
      }
      _slots[_top++] = _bluetooth_local;
      return true;
    }

    if (!is_static && owner == BLUETOOTH_LOCAL)
    {
      if (name == "getDiscoveryAgent" && signature == "()Ljavax/bluetooth/DiscoveryAgent;")
      {
        _slots[_top - 1] = *_heap.field(values[0], 0);
        return true;
      }
      if (name == "getFriendlyName" && signature == "()Ljava/lang/String;")
      {
        _slots[_top - 1] = decode("Pixeler");
        return _slots[_top - 1].kind == Kind::STRING;
      }
      if (name == "setDiscoverable" && signature == "(I)Z")
      {
        _top -= args;
        _slots[_top++] = {0, Kind::INT};
        return true;
      }
    }

    if (!is_static && owner == BLUETOOTH_AGENT)
    {
      if (name == "retrieveDevices" && signature == "(I)[Ljavax/bluetooth/RemoteDevice;")
      {
        if (values[1].bits > 1)
          return raiseException("java/lang/IllegalArgumentException");

        _top -= args;
        _slots[_top++] = {0, Kind::NIL};
        return true;
      }
      if (name == "searchServices" &&
          signature == "([I[Ljavax/bluetooth/UUID;Ljavax/bluetooth/RemoteDevice;Ljavax/bluetooth/DiscoveryListener;)I")
      {
        if (values[2].kind == Kind::NIL || values[3].kind == Kind::NIL || values[4].kind == Kind::NIL)
          return raiseException(NULL_POINTER);
        if (_bluetooth_service_listener.kind == Kind::OBJECT)
          return raiseException("javax/bluetooth/BluetoothStateException");
        uint32_t count = 0;
        const Slot* uuids = _heap.references(values[2], count);
        if (!uuids || !count)
          return raiseException("java/lang/IllegalArgumentException");
        for (uint32_t i = 0; i < count; ++i)
          if (uuids[i].kind == Kind::NIL)
            return raiseException(NULL_POINTER);

        _bluetooth_service_id = _bluetooth_service_id == INT32_MAX ? 1 : _bluetooth_service_id + 1;
        _bluetooth_service_listener = values[4];
        _bluetooth_service_result = 4;
        _bluetooth_service_phase = 2;
        _top -= args;
        _slots[_top++] = {_bluetooth_service_id, Kind::INT};
        return true;
      }
      if (name == "cancelServiceSearch" && signature == "(I)Z")
      {
        const bool pending = _bluetooth_service_listener.kind == Kind::OBJECT && values[1].bits == _bluetooth_service_id;
        if (pending)
        {
          _bluetooth_service_result = 2;
          _bluetooth_service_phase = 2;
        }
        _top -= args;
        _slots[_top++] = {pending, Kind::INT};
        return true;
      }
      if (name == "startInquiry" && signature == "(ILjavax/bluetooth/DiscoveryListener;)Z")
      {
        if (values[2].kind == Kind::NIL)
          return raiseException(NULL_POINTER);
        if (values[1].bits != 0x9e8b33 && values[1].bits != 0x9e8b00)
          return raiseException("java/lang/IllegalArgumentException");
        if (_bluetooth_listener.kind == Kind::OBJECT)
          return raiseException("javax/bluetooth/BluetoothStateException");

        _bluetooth_listener = values[2];
        _bluetooth_inquiry_result = 0;
        _bluetooth_inquiry_ready = true;
        _top -= args;
        _slots[_top++] = {1, Kind::INT};
        return true;
      }
      if (name == "cancelInquiry" && signature == "(Ljavax/bluetooth/DiscoveryListener;)Z")
      {
        if (values[1].kind == Kind::NIL)
          return raiseException(NULL_POINTER);
        const bool pending = _bluetooth_listener.kind == Kind::OBJECT && values[1].bits == _bluetooth_listener.bits;
        if (pending)
        {
          _bluetooth_inquiry_result = 5;
          _bluetooth_inquiry_ready = true;
        }
        _top -= args;
        _slots[_top++] = {pending, Kind::INT};
        return true;
      }
    }

    if (is_static && owner == BLUETOOTH_REMOTE && name == "getRemoteDevice" &&
        signature == "(Ljavax/microedition/io/Connection;)Ljavax/bluetooth/RemoteDevice;")
    {
      if (values[0].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (!instanceOf(values[0], BLUETOOTH_CHANNEL))
        return raiseException("java/lang/IllegalArgumentException");
      return raiseException("java/io/IOException");
    }

    if (!is_static && owner == BLUETOOTH_REMOTE)
    {
      if (name == "getBluetoothAddress" && signature == "()Ljava/lang/String;")
      {
        _slots[_top - 1] = *_heap.field(values[0], 0);
        return _slots[_top - 1].kind == Kind::STRING;
      }
      if (name == "getFriendlyName" && signature == "(Z)Ljava/lang/String;")
      {
        return raiseException("java/io/IOException");
      }
      if ((name == "authenticate" || name == "isAuthenticated" || name == "isTrustedDevice") && signature == "()Z")
      {
        _slots[_top - 1] = {0, Kind::INT};
        return true;
      }
      if ((name == "authorize" || name == "isAuthorized") && signature == "(Ljavax/microedition/io/Connection;)Z")
      {
        if (values[1].kind == Kind::NIL)
          return raiseException(NULL_POINTER);
        if (!instanceOf(values[1], BLUETOOTH_CHANNEL))
          return raiseException("java/lang/IllegalArgumentException");
        return raiseException("java/io/IOException");
      }
    }

    if (!is_static && owner == BLUETOOTH_DEVICE_CLASS && signature == "()I" &&
        (name == "getMajorDeviceClass" || name == "getMinorDeviceClass" || name == "getServiceClasses"))
    {
      const uint32_t record = _heap.field(values[0], 0)->bits;
      const uint32_t mask = name == "getMajorDeviceClass" ? 0x1f00u : name == "getMinorDeviceClass" ? 0xfcu :
                                                                                                      0xffe000u;
      _slots[_top - 1] = {record & mask, Kind::INT};
      return true;
    }

    if (!is_static && owner == BLUETOOTH_SERVICE)
    {
      const Slot* fields = _heap.field(values[0], 0);
      if (name == "getHostDevice" && signature == "()Ljavax/bluetooth/RemoteDevice;")
      {
        _slots[_top - 1] = fields[0];
        return true;
      }
      if (name == "getConnectionURL" && signature == "(IZ)Ljava/lang/String;")
      {
        if (values[1].bits > 2)
          return raiseException("java/lang/IllegalArgumentException");
        _top -= args;
        _slots[_top++] = {0, Kind::NIL};
        return true;
      }
    }

    if (!is_static && (instanceOf(values[0], BLUETOOTH_NOTIFIER) || instanceOf(values[0], BLUETOOTH_CHANNEL)))
    {
      if (name == "close" && signature == "()V")
      {
        _top -= args;
        return true;
      }
      if ((name == "acceptAndOpen" && signature == "()Ljavax/bluetooth/L2CAPConnection;") ||
          ((name == "getReceiveMTU" || name == "getTransmitMTU") && signature == "()I") ||
          (name == "ready" && signature == "()Z") || (name == "send" && signature == "([B)V") ||
          (name == "receive" && signature == "([B)I"))
        return raiseException("java/io/IOException");
    }

    if (!is_static && instanceOf(values[0], BLUETOOTH_UUID))
    {
      Slot* field = _heap.field(values[0], 0);
      if (!field) [[unlikely]]
        return false;

      if (opcode == 0xb7 && owner == BLUETOOTH_UUID && name == "<init>" &&
          (signature == "(J)V" || signature == "(Ljava/lang/String;Z)V"))
      {
        char digits[32];
        std::fill_n(digits, 32, '0');
        if (signature == "(J)V")
        {
          if (values[1].bits) [[unlikely]]
            return raiseException("java/lang/IllegalArgumentException");
          uint32_t value = values[2].bits;
          for (int i = 7; i >= 0; --i)
          {
            digits[i] = "0123456789abcdef"[value & 15];
            value >>= 4;
          }
          std::copy_n("00001000800000805f9b34fb", 24, digits + 8);
        }
        else
        {
          if (values[1].kind == Kind::NIL) [[unlikely]]
            return raiseException(NULL_POINTER);
          const auto text = _heap.stringValue(values[1]);
          const bool short_uuid = values[2].bits != 0;
          if (text.empty() || text.size() > (short_uuid ? 8u : 32u)) [[unlikely]]
            return raiseException("java/lang/IllegalArgumentException");
          const size_t offset = (short_uuid ? 8 : 32) - text.size();
          for (size_t i = 0; i < text.size(); ++i)
          {
            char16_t ch = text[i];
            if (ch >= u'A' && ch <= u'F')
              ch += u'a' - u'A';
            if (!((ch >= u'0' && ch <= u'9') || (ch >= u'a' && ch <= u'f'))) [[unlikely]]
              return raiseException("java/lang/NumberFormatException");
            digits[offset + i] = static_cast<char>(ch);
          }
          if (short_uuid)
            std::copy_n("00001000800000805f9b34fb", 24, digits + 8);
        }

        *field = decode({digits, sizeof(digits)});
        if (field->kind != Kind::STRING) [[unlikely]]
          return false;
        _top -= args;
        return true;
      }
      if (opcode == 0xb6 && name == "toString" && signature == "()Ljava/lang/String;" && field->kind == Kind::STRING)
      {
        const auto text = _heap.stringValue(*field);
        size_t first = 0;
        while (first + 1 < text.size() && text[first] == u'0')
          ++first;
        const Slot output = allocate(text.size() - first);
        uint32_t length = 0;
        char16_t* chars = _heap.chars(output, length);
        if (!chars) [[unlikely]]
          return false;
        std::copy(text.begin() + first, text.end(), chars);
        _slots[_top - 1] = output;
        return true;
      }
      if (opcode == 0xb6 && name == "equals" && signature == "(Ljava/lang/Object;)Z")
      {
        const Slot* other = instanceOf(values[1], BLUETOOTH_UUID) ? _heap.field(values[1], 0) : nullptr;
        const bool equal = other && field->kind == Kind::STRING && other->kind == Kind::STRING &&
            _heap.stringValue(*field) == _heap.stringValue(*other);
        _top -= args;
        _slots[_top++] = {equal, Kind::INT};
        return true;
      }
      if (opcode == 0xb6 && name == "hashCode" && signature == "()I" && field->kind == Kind::STRING)
      {
        uint32_t hash = 0;
        for (const char16_t ch : _heap.stringValue(*field))
          hash = hash * 31u + ch;
        _slots[_top - 1] = {hash, Kind::INT};
        return true;
      }
    }

    if (opcode == 0xb6 && owner == PRINT_STREAM && name == "println" && signature == "(Ljava/lang/String;)V")
    {
      String text;
      if (values[1].kind == Kind::NIL)
      {
        if (!text.concat("null")) [[unlikely]]
          return false;
      }
      else
      {
        Slot encoded{};
        if (!stringOp({STRING_CLASS, "getBytes", "()[B"}, values + 1, encoded)) [[unlikely]]
          return false;
        uint32_t length = 0;
        const uint8_t* bytes = _heap.bytes(encoded, length);
        if (!bytes || (length && !text.concat(reinterpret_cast<const char*>(bytes), length))) [[unlikely]]
          return false;
      }
      if (values[0].bits == 2)
        log_e("JME: %s", text.length() ? text.c_str() : "");
      else
        log_i("JME: %s", text.length() ? text.c_str() : "");
      _top -= args;
      return true;
    }

    if (opcode == 0xb6 && name == "platformRequest" && signature == "(Ljava/lang/String;)Z" &&
        instanceOf(values[0], MIDLET))
    {
      if (values[1].kind == Kind::NIL)
        return raiseException(NULL_POINTER);
      if (!_heap.stringValue(values[1]).empty())
      {
        log_i("JME: platformRequest: зовнішні посилання не підтримуються");
        return raiseException("javax/microedition/io/ConnectionNotFoundException");
      }
      _slots[_top - args] = {0, Kind::INT};
      --_top;
      return true;
    }

    if (opcode == 0xb6 && name == "printStackTrace" && signature == "()V" && instanceOf(values[0], THROWABLE))
    {
      MethodCode code;
      const ClassFile* declaring = lookup(_heap.classOf(values[0]), name, signature, code);
      if (declaring)
        return !(code.access & 8) && enter(*declaring, name, code, 1);

      const LoadedClass* type = _heap.classOf(values[0]);
      const Slot* message = _heap.field(values[0], 0);
      String text;
      if (message && message->kind == Kind::STRING)
      {
        Slot encoded{};
        if (!stringOp({STRING_CLASS, "getBytes", "()[B"}, message, encoded)) [[unlikely]]
          return false;
        uint32_t length = 0;
        const uint8_t* bytes = _heap.bytes(encoded, length);
        if (!bytes || (length && !text.concat(reinterpret_cast<const char*>(bytes), length))) [[unlikely]]
          return false;
      }
      log_e("JME: %.*s%s%s (поточний стек)", static_cast<int>(type->name.size()), type->name.data(),
            text.length() ? ": " : "", text.length() ? text.c_str() : "");
      for (uint16_t depth = _depth; depth; --depth)
      {
        const Frame& item = _frames[depth - 1];
        const auto class_name = item.owner->getName();
        log_e("JME:   %.*s.%.*s pc=%u", static_cast<int>(class_name.size()), class_name.data(),
              static_cast<int>(item.name.size()), item.name.data(), item.instruction);
      }
      --_top;
      return true;
    }

    if (opcode == 0xb6 && owner == STRING_BUFFER && name == "append" &&
        signature == "(Ljava/lang/Object;)Ljava/lang/StringBuffer;")
    {
      frame.append_pending = true;
      if (values[1].kind == Kind::NIL)
        return true;

      MethodCode code;
      const ClassFile* declaring = lookup(_heap.classOf(values[1]), "toString", "()Ljava/lang/String;", code);
      if (declaring)
        return !(code.access & 8) && enter(*declaring, "toString", code, 1, "Ljava/lang/String;");

      return dispatchObject(0xb6, {OBJECT_CLASS, "toString", "()Ljava/lang/String;"}, 1);
    }

    if (is_static && name == "toString" &&
        ((owner == INTEGER && signature == "(I)Ljava/lang/String;") ||
         (owner == LONG && signature == "(J)Ljava/lang/String;")))
    {
      Slot output{};
      if (!stringOp({STRING_CLASS, "valueOf", signature}, values, output)) [[unlikely]]
        return raiseException("java/lang/OutOfMemoryError");
      _top -= args;
      _slots[_top++] = output;
      return true;
    }

    if (is_static && owner == STRING_CLASS && name == "valueOf")
    {
      if (signature == "(Ljava/lang/Object;)Ljava/lang/String;")
      {
        if (values[0].kind == Kind::NIL)
        {
          _slots[_top - 1] = decode("null");
          return _slots[_top - 1].kind == Kind::STRING;
        }

        MethodCode code;
        const ClassFile* declaring = lookup(_heap.classOf(values[0]), "toString", "()Ljava/lang/String;", code);
        if (declaring)
          return !(code.access & 8) && enter(*declaring, "toString", code, 1, "Ljava/lang/String;");

        return dispatchObject(0xb6, {OBJECT_CLASS, "toString", "()Ljava/lang/String;"}, 1);
      }

      if (signature == "([C)Ljava/lang/String;" || signature == "([CII)Ljava/lang/String;")
      {
        if (values[0].kind == Kind::NIL)
          return raiseException(NULL_POINTER);

        uint32_t length = 0;
        if (!_heap.chars(values[0], length)) [[unlikely]]
          return false;
        if (args == 3 && (values[1].bits > length || values[2].bits > length - values[1].bits))
          return raiseException("java/lang/StringIndexOutOfBoundsException");
      }

      Slot output{};
      if (!stringOp(method, values, output)) [[unlikely]]
        return false;

      _top -= args;
      _slots[_top++] = output;
      return true;
    }

    if (!is_static && (opcode == 0xb6 || opcode == 0xb7 || opcode == 0xb9) &&
        ((name == "toString" && signature == "()Ljava/lang/String;") ||
         (name == "hashCode" && signature == "()I") ||
         (name == "equals" && signature == "(Ljava/lang/Object;)Z")))
    {
      const LoadedClass* target = opcode == 0xb7 ? resolve(owner) : _heap.classOf(values[0]);
      MethodCode code;
      const ClassFile* declaring = lookup(target, name, signature, code);
      if (declaring)
        return !(code.access & 8) && enter(*declaring, name, code, args, result);

      return dispatchObject(opcode == 0xb9 ? 0xb6 : opcode, {OBJECT_CLASS, name, signature}, args);
    }

    if (opcode == 0xb6 && name == "start" && signature == "()V" && instanceOf(values[0], THREAD))
    {
      MethodCode code;
      const ClassFile* declaring = lookup(_heap.classOf(values[0]), name, signature, code);
      if (declaring)
        return !(code.access & 8) && enter(*declaring, name, code, args, result);

      const Slot* state = _heap.field(values[0], 0);
      if (!state || state->kind != Kind::INT) [[unlikely]]
        return false;
      if (state->bits)
        return raiseException("java/lang/IllegalThreadStateException");

      Slot output{};
      if (!schedule({THREAD, name, signature}, values, output)) [[unlikely]]
        return false;

      _top -= args;
      return true;
    }

    if (!is_static && name != "<init>" && (opcode == 0xb6 || opcode == 0xb7 || opcode == 0xb9) &&
        (instanceOf(values[0], INPUT_STREAM) || instanceOf(values[0], OUTPUT_STREAM)))
    {
      const LoadedClass* symbolic = owner == DATA_INPUT_INTERFACE || owner == DATA_OUTPUT_INTERFACE ? _heap.classOf(values[0]) : resolve(owner);
      const LoadedClass* base = nativeBase(symbolic);
      if (!base) [[unlikely]]
        return false;

      const auto stream_owner = base->name;
      if (stream_owner != INPUT_STREAM && stream_owner != OUTPUT_STREAM && stream_owner != DATA_INPUT &&
          stream_owner != DATA_OUTPUT && stream_owner != BYTE_INPUT && stream_owner != BYTE_OUTPUT) [[unlikely]]
        return false;

      MethodCode code;
      const ClassFile* declaring = lookup(opcode == 0xb7 ? symbolic : _heap.classOf(values[0]), name, signature, code);
      if (declaring)
        return !(code.access & 8) && enter(*declaring, name, code, args, result);

      Slot stream = values[0];
      uint16_t wrappers = 0;
      while (instanceOf(stream, DATA_INPUT) || instanceOf(stream, DATA_OUTPUT))
      {
        if (++wrappers > MAX_FRAMES)
          return raiseException("java/io/IOException");

        const Slot* wrapper = _heap.field(stream, 0);
        if (!wrapper) [[unlikely]]
          return false;

        stream = wrapper[0];
      }

      const bool output = instanceOf(stream, OUTPUT_STREAM);
      const bool delegate = stream.bits != values[0].bits &&
          (name == "read" || name == "write" || name == "skip" || name == "available" ||
           name == "close" || name == "flush" || name == "mark" || name == "reset" || name == "markSupported") &&
          lookup(_heap.classOf(stream), name, signature, code);
      if (delegate || lookup(_heap.classOf(stream), output ? "write" : "read", output ? "(I)V" : "()I", code))
      {
        std::string_view exception;
        if (!startJavaStream(frame, {stream_owner, name, signature}, stream, args, exception))
          return !exception.empty() && raiseException(exception);

        return true;
      }

      Slot output_slots[2]{};
      std::string_view exception;
      if (!streamOp({stream_owner, name, signature}, values, output_slots, exception))
        return !exception.empty() && raiseException(exception);

      _top -= args;
      for (const Slot value : output_slots)
        if (value.kind != Kind::EMPTY)
          _slots[_top++] = value;

      return true;
    }

    if (opcode == 0xb6 && args == 2 &&
        ((name == "setCommandListener" && signature == "(Ljavax/microedition/lcdui/CommandListener;)V") ||
         ((name == "addCommand" || name == "removeCommand") && signature == "(Ljavax/microedition/lcdui/Command;)V")) &&
        instanceOf(values[0], CANVAS))
    {
      if (instanceOf(values[0], FULL_CANVAS) && (name == "addCommand" || name == "setCommandListener"))
      {
        MethodCode code;
        const ClassFile* declaring = lookup(_heap.classOf(values[0]), name, signature, code);
        if (declaring)
          return !(code.access & 8) && enter(*declaring, name, code, args, result);
        return raiseException("java/lang/IllegalStateException");
      }
      Slot* fields = _heap.field(values[0], instanceOf(values[0], GAME_CANVAS) ? 2 : 0);
      if (!fields) [[unlikely]]
        return false;

      if (name == "setCommandListener")
      {
        fields[0] = values[1];
      }
      else if (values[1].kind == Kind::OBJECT)
      {
        uint32_t capacity = 0;
        Slot* commands = _heap.references(fields[1], capacity);
        uint32_t free_index = capacity;
        for (uint32_t i = 0; i < capacity; ++i)
        {
          if (commands[i].kind == Kind::NIL)
          {
            free_index = std::min(free_index, i);
          }
          else if (commands[i].bits == values[1].bits)
          {
            if (name == "removeCommand")
            {
              commands[i] = {0, Kind::NIL};
              if (_current.kind == Kind::OBJECT && _current.bits == values[0].bits)
                _dirty = canvasRegion(nullptr);
            }

            _top -= 2;
            return true;
          }
        }
        if (name == "addCommand")
        {
          if (free_index == capacity)
          {
            const uint32_t count = capacity ? capacity * 2 : 2;
            if (!resizeReferences(fields[1], capacity, count)) [[unlikely]]
              return false;

            commands = _heap.references(fields[1], capacity);
          }
          commands[free_index] = values[1];
          if (_current.kind == Kind::OBJECT && _current.bits == values[0].bits)
            _dirty = canvasRegion(nullptr);
        }
      }
      else if (name == "addCommand")
      {
        return raiseException(NULL_POINTER);
      }

      _top -= 2;
      return true;
    }

    if (owner == MEDIA_MANAGER || owner == PLAYER ||
        (owner == MEDIA_CONTROLLABLE && name == "getControl" &&
         signature == "(Ljava/lang/String;)Ljavax/microedition/media/Control;"))
    {
      if (owner == MEDIA_MANAGER ? (!is_static || name != "createPlayer") : (opcode != 0xb9 && opcode != 0xb6)) [[unlikely]]
        return false;
      if (wide(result) && _top - args + 2 > frame.limit) [[unlikely]]
        return false;

      if (owner == MEDIA_MANAGER && signature == "(Ljava/io/InputStream;Ljava/lang/String;)Ljavax/microedition/media/Player;" &&
          values[0].kind != Kind::NIL && instanceOf(values[0], INPUT_STREAM))
      {
        Slot stream = values[0];
        MethodCode code;
        const ClassFile* reader = lookup(_heap.classOf(stream), "read", "()I", code);
        uint16_t wrappers = 0;
        while (!reader && instanceOf(stream, DATA_INPUT))
        {
          if (++wrappers > MAX_FRAMES)
            return raiseException("java/io/IOException");

          const Slot* wrapper = _heap.field(stream, 0);
          if (!wrapper) [[unlikely]]
            return false;

          stream = wrapper[0];
          reader = lookup(_heap.classOf(stream), "read", "()I", code);
        }
        if (reader)
        {
          if (code.access & 8) [[unlikely]]
            return false;

          frame.image_stream = stream;
          frame.media_mime = values[1];
          frame.image_buffer = allocate(256, 8);
          if (frame.image_buffer.kind != Kind::ARRAY) [[unlikely]]
            return false;

          frame.image_size = 0;
          frame.image_pending = true;
          frame.image_waiting = false;
          frame.media_pending = true;
          return true;
        }
      }

      return mediaOp(method, args);
    }

    if (owner == VOLUME_CONTROL && (opcode == 0xb9 || opcode == 0xb6))
      return volumeOp(method, args);

    if (owner == RECORD_ENUMERATION && opcode == 0xb9 && instanceOf(values[0], RMS_ENUMERATION))
      return recordEnumerationOp(method, args);

    if (owner == RECORD_STORE)
    {
      const bool factory = name == "listRecordStores" || name == "openRecordStore" || name == "deleteRecordStore";
      if (opcode != (factory ? 0xb8 : 0xb6) || (!args && _top >= frame.limit)) [[unlikely]]
        return false;

      return recordStoreOp(method, args);
    }

    if (owner == DIRECT_GRAPHICS && (opcode == 0xb9 || opcode == 0xb6))
      return directGraphicsOp(method, args);

    if (owner == FONT || owner == GRAPHICS)
    {
      const bool factory = owner == FONT && (name == "getFont" || name == "getDefaultFont");
      if (opcode != (factory ? 0xb8 : 0xb6) || (!args && _top >= frame.limit)) [[unlikely]]
        return false;

      Slot output{};
      if (!fontOp(method, values, output)) [[unlikely]]
      {
        if (owner == GRAPHICS && name == "setFont")
          log_e("JME: Graphics.setFont: графічний контекст недоступний, тип=%u", static_cast<unsigned>(values[0].kind));
        return false;
      }

      _top -= args;
      if (output.kind != Kind::EMPTY)
        _slots[_top++] = output;

      return true;
    }

    if (!is_static && (owner == ENUMERATION || owner == HASHTABLE_ENUMERATION) &&
        instanceOf(values[0], HASHTABLE_ENUMERATION) &&
        ((name == "hasMoreElements" && signature == "()Z") ||
         (name == "nextElement" && signature == "()Ljava/lang/Object;")))
    {
      Slot* state = _heap.field(values[0], 0);
      if (!state || state[1].kind != Kind::INT || state[2].kind != Kind::INT || state[2].bits > 2) [[unlikely]]
        return false;

      if (state[2].bits == 2)
      {
        const Slot* vec = _heap.field(state[0], 0);
        if (!vec || vec[1].kind != Kind::INT) [[unlikely]]
          return false;

        const uint32_t size = vec[1].bits;
        const uint32_t index = state[1].bits;
        if (name == "hasMoreElements")
        {
          _slots[_top - 1] = {index < size, Kind::INT};
          return true;
        }
        if (index >= size) [[unlikely]]
          return raiseException("java/util/NoSuchElementException");

        uint32_t cap = 0;
        const Slot* data = _heap.references(vec[0], cap);
        if (!data || index >= cap) [[unlikely]]
          return false;

        state[1].bits = index + 1;
        _slots[_top - 1] = data[index];
        return true;
      }

      const Slot* table = _heap.field(state[0], 0);
      uint32_t slots = 0;
      const Slot* data = table ? _heap.references(table[0], slots) : nullptr;
      if (!data || (slots & 1) || state[1].bits > slots / 2) [[unlikely]]
        return false;

      uint32_t index = state[1].bits;
      while (index < slots / 2 && data[index * 2].kind == Kind::NIL)
        ++index;

      if (name == "hasMoreElements")
      {
        _slots[_top - 1] = {index < slots / 2, Kind::INT};
        return true;
      }
      if (index == slots / 2) [[unlikely]]
        return raiseException("java/util/NoSuchElementException");

      state[1].bits = index + 1;
      _slots[_top - 1] = data[index * 2 + state[2].bits];
      return true;
    }

    if (nativeFields(owner))
    {
      const bool thread_static = owner == THREAD && ((name == "sleep" && signature == "(J)V") || (name == "yield" && signature == "()V"));
      const bool parse_byte = owner == BYTE && name == "parseByte" && signature == "(Ljava/lang/String;)B";
      const bool parse = parse_byte || (owner == INTEGER && name == "parseInt" && signature == "(Ljava/lang/String;)I");
      if (is_static != (thread_static || parse) || (!is_static && opcode != 0xb6 && opcode != 0xb7)) [[unlikely]]
        return false;

      if (owner == THREAD && is_static && name == "sleep" && signature == "(J)V")
      {
        if (longBits(values) > INT64_MAX)
          return raiseException("java/lang/IllegalArgumentException");

        bool& interrupted = _active ? _active->interrupted : _main_interrupted;
        if (interrupted)
        {
          interrupted = false;
          return raiseException("java/lang/InterruptedException");
        }
      }

      if (owner == INPUT_STREAM || owner == OUTPUT_STREAM || owner == DATA_INPUT || owner == BYTE_INPUT ||
          owner == DATA_OUTPUT || owner == BYTE_OUTPUT)
      {
        Slot output[2]{};
        std::string_view exception;
        if (!streamOp(method, values, output, exception))
          return !exception.empty() && raiseException(exception);

        _top -= args;
        for (const Slot value : output)
          if (value.kind != Kind::EMPTY)
            _slots[_top++] = value;

        return true;
      }

      Slot output{};
      if (owner == COMMAND)
      {
        Slot* fields = _heap.field(values[0], 0);
        if (!fields) [[unlikely]]
          return false;

        if (name == "<init>" && signature == "(Ljava/lang/String;II)V")
        {
          if (values[1].kind != Kind::STRING || !values[2].bits || values[2].bits > 8) [[unlikely]]
            return false;

          std::copy_n(values + 1, 3, fields);
        }
        else if (fields[0].kind != Kind::STRING) [[unlikely]]
          return false;
        else if (name == "getLabel" && signature == "()Ljava/lang/String;")
          output = fields[0];
        else if (name == "getCommandType" && signature == "()I")
          output = fields[1];
        else if (name == "getPriority" && signature == "()I")
          output = fields[2];
        else
          return false;
      }
      else if (owner == THROWABLE || !exceptionParent(owner).empty())
      {
        Slot* message = _heap.field(values[0], 0);
        if (!message) [[unlikely]]
          return false;

        if (name == "<init>" && (signature == "()V" || signature == "(Ljava/lang/String;)V"))
          *message = signature == "()V" ? Slot{0, Kind::NIL} : values[1];
        else if (name == "getMessage" && signature == "()Ljava/lang/String;")
          output = message->kind == Kind::EMPTY ? Slot{0, Kind::NIL} : *message;
        else
          return false;
      }
      else if (owner == STRING_CLASS || owner == STRING_BUFFER || parse)
      {
        if (owner == STRING_CLASS)
        {
          const bool string_argument = (name == "concat" && signature == "(Ljava/lang/String;)Ljava/lang/String;") ||
              (name == "startsWith" && (signature == "(Ljava/lang/String;)Z" || signature == "(Ljava/lang/String;I)Z")) ||
              (name == "compareTo" && signature == "(Ljava/lang/String;)I") ||
              ((name == "indexOf" || name == "lastIndexOf") &&
               (signature == "(Ljava/lang/String;)I" || signature == "(Ljava/lang/String;I)I")) ||
              (name == "<init>" && (signature == "(Ljava/lang/String;)V" || signature == "(Ljava/lang/StringBuffer;)V"));
          if (string_argument && values[1].kind == Kind::NIL) [[unlikely]]
            return raiseException(NULL_POINTER);
          if (name == "regionMatches" &&
              ((signature == "(ZILjava/lang/String;II)Z" && values[3].kind == Kind::NIL) ||
               (signature == "(ILjava/lang/String;II)Z" && values[2].kind == Kind::NIL))) [[unlikely]]
            return raiseException(NULL_POINTER);
          if (name == "substring" && (signature == "(I)Ljava/lang/String;" || signature == "(II)Ljava/lang/String;"))
          {
            const uint32_t length = _heap.stringValue(values[0]).size();
            const uint32_t end = signature == "(I)Ljava/lang/String;" ? length : values[2].bits;
            if (values[1].bits > end || end > length) [[unlikely]]
              return raiseException("java/lang/StringIndexOutOfBoundsException");
          }
          if (name == "getChars" && signature == "(II[CI)V")
          {
            if (values[3].kind == Kind::NIL) [[unlikely]]
              return raiseException(NULL_POINTER);
            uint32_t capacity = 0;
            if (!_heap.chars(values[3], capacity)) [[unlikely]]
              return false;
            const uint32_t length = _heap.stringValue(values[0]).size();
            const uint32_t start = values[1].bits;
            const uint32_t end = values[2].bits;
            const uint32_t offset = values[4].bits;
            if (start > end || end > length || offset > capacity || end - start > capacity - offset) [[unlikely]]
              return raiseException("java/lang/StringIndexOutOfBoundsException");
          }
        }
        if (owner == STRING_BUFFER && ((name == "charAt" && signature == "(I)C") || (name == "deleteCharAt" && signature == "(I)Ljava/lang/StringBuffer;")))
        {
          const Slot* fields = _heap.field(values[0], 0);
          if (fields && fields[1].kind == Kind::INT && values[1].bits >= fields[1].bits) [[unlikely]]
            return raiseException("java/lang/StringIndexOutOfBoundsException");
        }
        if (owner == STRING_BUFFER && name == "setLength" && signature == "(I)V")
        {
          if (values[1].bits > INT32_MAX) [[unlikely]]
            return raiseException("java/lang/StringIndexOutOfBoundsException");

          const Slot* fields = _heap.field(values[0], 0);
          uint32_t capacity = 0;
          if (!fields || fields[1].kind != Kind::INT || !_heap.chars(fields[0], capacity) || fields[1].bits > capacity) [[unlikely]]
            return false;
        }
        if (owner == STRING_BUFFER && name == "getChars" && signature == "(II[CI)V")
        {
          if (values[3].kind == Kind::NIL) [[unlikely]]
            return raiseException(NULL_POINTER);
          uint32_t capacity = 0;
          if (!_heap.chars(values[3], capacity)) [[unlikely]]
            return false;
          const Slot* fields = _heap.field(values[0], 0);
          if (!fields || fields[1].kind != Kind::INT) [[unlikely]]
            return false;
          const uint32_t start = values[1].bits;
          const uint32_t end = values[2].bits;
          const uint32_t offset = values[4].bits;
          if (start > end || end > fields[1].bits || offset > capacity || end - start > capacity - offset) [[unlikely]]
            return raiseException("java/lang/StringIndexOutOfBoundsException");
        }
        if (owner == STRING_BUFFER && name == "<init>" && signature == "(Ljava/lang/String;)V" && values[1].kind == Kind::NIL)
          return raiseException(NULL_POINTER);
        if (owner == STRING_BUFFER && name == "append" &&
            (signature == "([C)Ljava/lang/StringBuffer;" || signature == "([CII)Ljava/lang/StringBuffer;"))
        {
          if (values[1].kind == Kind::NIL) [[unlikely]]
            return raiseException(NULL_POINTER);
          if (signature == "([CII)Ljava/lang/StringBuffer;")
          {
            uint32_t length = 0;
            if (!_heap.chars(values[1], length)) [[unlikely]]
              return false;
            if (values[2].bits > length || values[3].bits > length - values[2].bits) [[unlikely]]
              return raiseException("java/lang/IndexOutOfBoundsException");
          }
        }
        if (owner == STRING_CLASS && name == "<init>" && (signature == "([C)V" || signature == "([CII)V"))
        {
          if (values[1].kind == Kind::NIL)
            return raiseException(NULL_POINTER);
          if (signature == "([CII)V")
          {
            uint32_t length = 0;
            if (!_heap.chars(values[1], length)) [[unlikely]]
              return false;
            if (values[2].bits > length || values[3].bits > length - values[2].bits) [[unlikely]]
              return raiseException("java/lang/StringIndexOutOfBoundsException");
          }
        }
        if (owner == STRING_CLASS && name == "<init>" &&
            (signature == "([B)V" || signature == "([BII)V" || signature == "([BLjava/lang/String;)V" ||
             signature == "([BIILjava/lang/String;)V"))
        {
          if (values[1].kind == Kind::NIL)
            return raiseException(NULL_POINTER);

          const bool range = signature == "([BII)V" || signature == "([BIILjava/lang/String;)V";
          const bool named = signature == "([BLjava/lang/String;)V" || signature == "([BIILjava/lang/String;)V";
          if (range)
          {
            uint32_t length = 0;
            if (!_heap.bytes(values[1], length)) [[unlikely]]
              return false;
            if (values[2].bits > length || values[3].bits > length - values[2].bits)
              return raiseException("java/lang/IndexOutOfBoundsException");
          }
          if (named)
          {
            const Slot encoding = values[range ? 4 : 2];
            if (encoding.kind == Kind::NIL)
              return raiseException(NULL_POINTER);
            if (textEncoding(_heap.stringValue(encoding)) == TextEncoding::UNSUPPORTED) [[unlikely]]
            {
              log_e("JME: String: непідтримуване кодування для декодування байтів");
              return raiseException("java/io/UnsupportedEncodingException");
            }
          }
        }
        if (owner == STRING_CLASS && name == "getBytes" && signature == "(Ljava/lang/String;)[B")
        {
          if (values[1].kind == Kind::NIL)
            return raiseException(NULL_POINTER);
          if (textEncoding(_heap.stringValue(values[1])) == TextEncoding::UNSUPPORTED)
            return raiseException("java/io/UnsupportedEncodingException");
        }
        const MemberRef string_method = parse_byte ? MemberRef{INTEGER, "parseInt", "(Ljava/lang/String;)I"} : method;
        if (!stringOp(string_method, values, output)) [[unlikely]]
        {
          if (parse)
            return raiseException("java/lang/NumberFormatException");
          if (owner == STRING_BUFFER && name == "setLength" && signature == "(I)V")
            return raiseException("java/lang/OutOfMemoryError");
          if (owner == STRING_CLASS && name == "concat" && signature == "(Ljava/lang/String;)Ljava/lang/String;")
            return raiseException("java/lang/OutOfMemoryError");
          return false;
        }
        if (parse_byte && output.bits > 127 && output.bits < 0xffffff80u) [[unlikely]]
          return raiseException("java/lang/NumberFormatException");
      }
      else if (owner == HASHTABLE)
      {
        Slot* fields = _heap.field(values[0], 0);
        if (!fields) [[unlikely]]
          return false;

        if (name == "<init>" && (signature == "()V" || signature == "(I)V"))
        {
          const uint32_t requested = signature == "()V" ? 11 : values[1].bits;
          if (requested > INT32_MAX) [[unlikely]]
            return raiseException("java/lang/IllegalArgumentException");

          const uint32_t capacity = std::max<uint32_t>(1, requested);
          if (capacity > INT32_MAX / 2) [[unlikely]]
            return raiseException("java/lang/OutOfMemoryError");

          if (!resizeReferences(fields[0], 0, capacity * 2)) [[unlikely]]
            return raiseException("java/lang/OutOfMemoryError");

          fields[1] = {0, Kind::INT};
        }
        else if (name == "size" && signature == "()I")
        {
          if (fields[1].kind != Kind::INT) [[unlikely]]
            return false;

          output = fields[1];
        }
        else if (name == "isEmpty" && signature == "()Z")
        {
          if (fields[1].kind != Kind::INT) [[unlikely]]
            return false;

          output = {fields[1].bits == 0, Kind::INT};
        }
        else if (name == "clear" && signature == "()V")
        {
          uint32_t slots = 0;
          Slot* data = _heap.references(fields[0], slots);
          if (!data || fields[1].kind != Kind::INT) [[unlikely]]
            return false;

          std::fill_n(data, slots, Slot{0, Kind::NIL});
          fields[1].bits = 0;
        }
        else if ((name == "keys" || name == "elements") && signature == "()Ljava/util/Enumeration;")
        {
          if (fields[1].kind != Kind::INT) [[unlikely]]
            return false;

          LoadedClass* type = resolve(HASHTABLE_ENUMERATION);
          if (!type) [[unlikely]]
            return false;

          output = createObject(*type);
          if (output.kind != Kind::OBJECT) [[unlikely]]
            return raiseException("java/lang/OutOfMemoryError");

          Slot* state = _heap.field(output, 0);
          state[0] = values[0];
          state[1] = {0, Kind::INT};
          state[2] = {name == "elements", Kind::INT};
        }
        else if (((name == "get" || name == "remove") && signature == "(Ljava/lang/Object;)Ljava/lang/Object;") ||
                 (name == "containsKey" && signature == "(Ljava/lang/Object;)Z") ||
                 (name == "put" && signature == "(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;"))
        {
          const bool put = name == "put";
          const bool contains_key = name == "containsKey";
          const Slot key = values[1];
          if (key.kind == Kind::NIL || (put && values[2].kind == Kind::NIL)) [[unlikely]]
            return raiseException(NULL_POINTER);

          const bool integer = instanceOf(key, INTEGER);
          const bool short_number = instanceOf(key, SHORT);
          if (key.kind == Kind::OBJECT && !integer && !short_number)
          {
            MethodCode code;
            const LoadedClass* type = _heap.classOf(key);
            const LoadedClass* base = nativeBase(type);
            if (lookup(type, "hashCode", "()I", code) || lookup(type, "equals", "(Ljava/lang/Object;)Z", code) ||
                (base && base->name != OBJECT_CLASS)) [[unlikely]]
            {
              log_e("JME: Hashtable: клас ключа або його hashCode/equals поки не підтримується");
              return false;
            }
          }
          else if (key.kind != Kind::STRING && key.kind != Kind::ARRAY && !integer && !short_number) [[unlikely]]
          {
            log_e("JME: Hashtable: непідтримуваний тип ключа");
            return false;
          }

          const auto hashKey = [&](Slot item) -> uint32_t
          {
            if (item.kind == Kind::STRING)
            {
              uint32_t hash = 0;
              for (const char16_t unit : _heap.stringValue(item))
                hash = hash * 31u + unit;
              return hash;
            }
            if (instanceOf(item, INTEGER) || instanceOf(item, SHORT))
              return _heap.field(item, 0)->bits;
            return item.bits ^ (static_cast<uint32_t>(item.kind) * 2654435761u);
          };

          uint32_t slots = 0;
          Slot* data = _heap.references(fields[0], slots);
          if (!data || slots < 2 || (slots & 1) || fields[1].kind != Kind::INT || fields[1].bits >= slots / 2) [[unlikely]]
            return false;

          uint32_t capacity = slots / 2;
          uint32_t index = (hashKey(key) & 0x7fffffffu) % capacity;
          while (data[index * 2].kind != Kind::NIL)
          {
            const Slot existing = data[index * 2];
            bool equal = existing.kind == key.kind && existing.bits == key.bits;
            if (!equal && key.kind == Kind::STRING && existing.kind == Kind::STRING)
              equal = _heap.stringValue(key) == _heap.stringValue(existing);
            else if (!equal && ((integer && instanceOf(existing, INTEGER)) || (short_number && instanceOf(existing, SHORT))))
              equal = _heap.field(key, 0)->bits == _heap.field(existing, 0)->bits;

            if (equal)
              break;

            index = (index + 1) % capacity;
          }

          if (data[index * 2].kind != Kind::NIL)
          {
            output = contains_key ? Slot{1, Kind::INT} : data[index * 2 + 1];
            if (put)
              data[index * 2 + 1] = values[2];
            else if (name == "remove")
            {
              data[index * 2] = {0, Kind::NIL};
              data[index * 2 + 1] = {0, Kind::NIL};
              --fields[1].bits;

              uint32_t scan = (index + 1) % capacity;
              while (data[scan * 2].kind != Kind::NIL)
              {
                const Slot moved_key = data[scan * 2];
                const Slot moved_value = data[scan * 2 + 1];
                data[scan * 2] = {0, Kind::NIL};
                data[scan * 2 + 1] = {0, Kind::NIL};

                uint32_t destination = (hashKey(moved_key) & 0x7fffffffu) % capacity;
                while (data[destination * 2].kind != Kind::NIL)
                  destination = (destination + 1) % capacity;
                data[destination * 2] = moved_key;
                data[destination * 2 + 1] = moved_value;
                scan = (scan + 1) % capacity;
              }
            }
          }
          else if (!put)
          {
            output = contains_key ? Slot{0, Kind::INT} : Slot{0, Kind::NIL};
          }
          else
          {
            if (fields[1].bits >= capacity - std::max<uint32_t>(1, capacity / 4))
            {
              if (capacity > (INT32_MAX / 2 - 1) / 2) [[unlikely]]
                return raiseException("java/lang/OutOfMemoryError");

              const uint32_t next_capacity = capacity * 2 + 1;
              Slot next = _heap.allocateSlots(nullptr, OBJECT_CLASS, next_capacity * 2);
              if (next.kind == Kind::EMPTY)
              {
                collect();
                next = _heap.allocateSlots(nullptr, OBJECT_CLASS, next_capacity * 2);
              }
              if (next.kind != Kind::ARRAY) [[unlikely]]
                return raiseException("java/lang/OutOfMemoryError");

              data = _heap.references(fields[0], slots);
              uint32_t next_slots = 0;
              Slot* target = _heap.references(next, next_slots);
              for (uint32_t i = 0; i < capacity; ++i)
              {
                if (data[i * 2].kind == Kind::NIL)
                  continue;

                uint32_t destination = (hashKey(data[i * 2]) & 0x7fffffffu) % next_capacity;
                while (target[destination * 2].kind != Kind::NIL)
                  destination = (destination + 1) % next_capacity;
                target[destination * 2] = data[i * 2];
                target[destination * 2 + 1] = data[i * 2 + 1];
              }
              fields[0] = next;
              data = target;
              capacity = next_capacity;
              index = (hashKey(key) & 0x7fffffffu) % capacity;
              while (data[index * 2].kind != Kind::NIL)
                index = (index + 1) % capacity;
            }
            data[index * 2] = key;
            data[index * 2 + 1] = values[2];
            ++fields[1].bits;
            output = {0, Kind::NIL};
          }
        }
        else
          return false;
      }
      else if (owner == VECTOR)
      {
        if (name == "elements" && signature == "()Ljava/util/Enumeration;")
        {
          LoadedClass* type = resolve(HASHTABLE_ENUMERATION);
          if (!type) [[unlikely]]
            return false;

          output = createObject(*type);
          if (output.kind != Kind::OBJECT) [[unlikely]]
            return raiseException("java/lang/OutOfMemoryError");

          Slot* state = _heap.field(output, 0);
          state[0] = values[0];
          state[1] = {0, Kind::INT};
          state[2] = {2, Kind::INT};
        }
        else if (name == "copyInto" && signature == "([Ljava/lang/Object;)V")
        {
          if (values[1].kind == Kind::NIL) [[unlikely]]
          {
            log_e("JME: Vector.copyInto: цільовий масив дорівнює null");
            return raiseException(NULL_POINTER);
          }
          const Slot* fields = _heap.field(values[0], 0);
          uint32_t source_capacity = 0;
          uint32_t target_capacity = 0;
          const bool deferred = fields && fields[0].kind == Kind::INT;
          const Slot* source = fields && !deferred ? _heap.references(fields[0], source_capacity) : nullptr;
          if (deferred)
            source_capacity = fields[0].bits;
          Slot* target = _heap.references(values[1], target_capacity);
          if (!fields || !target || (!deferred && !source) || fields[1].kind != Kind::INT ||
              fields[1].bits > source_capacity || (deferred && fields[1].bits)) [[unlikely]]
          {
            log_e("JME: Vector.copyInto: некоректний стан Vector або тип масиву");
            return false;
          }
          const uint32_t size = fields[1].bits;
          if (size > target_capacity) [[unlikely]]
          {
            log_e("JME: Vector.copyInto: масив замалий, елементів=%u, місткість=%u", size, target_capacity);
            return raiseException("java/lang/ArrayIndexOutOfBoundsException");
          }
          const auto component = _heap.component(values[1]);
          for (uint32_t i = 0; i < size; ++i)
          {
            if (source[i].kind != Kind::NIL && !instanceOf(source[i], component)) [[unlikely]]
            {
              log_e("JME: Vector.copyInto: несумісний елемент %u з типом %.*s", i,
                    static_cast<int>(component.size()), component.data());
              return raiseException("java/lang/ArrayStoreException");
            }
            target[i] = source[i];
          }
          _top -= args;
          return true;
        }
        else
        {
          std::string_view exception;
          if (!vectorOp(method, values, output, exception)) [[unlikely]]
          {
            if (!exception.empty())
              return raiseException(exception);

            if (name == "<init>" && (signature == "(I)V" || signature == "(II)V") && values[1].bits > INT32_MAX)
              return raiseException("java/lang/IllegalArgumentException");

            return false;
          }
        }
      }
      else if (owner == RANDOM)
      {
        Slot* seed = _heap.field(values[0], 0);
        if (!seed) [[unlikely]]
          return false;

        const uint64_t multiplier = 0x5deece66dULL;
        const uint64_t mask = (1ULL << 48) - 1;
        const auto nextBits = [&](uint8_t bits) -> uint32_t
        {
          const uint64_t next = (longBits(seed) * multiplier + 11) & mask;
          setLong(seed, next);
          return static_cast<uint32_t>(next >> (48 - bits));
        };
        if ((name == "<init>" && (signature == "()V" || signature == "(J)V")) ||
            (name == "setSeed" && signature == "(J)V"))
        {
          const uint64_t initial = signature == "()V" ? _now + values[0].bits : longBits(values + 1);
          setLong(seed, (initial ^ multiplier) & mask);
        }
        else if (!widePair(seed, 'J')) [[unlikely]]
          return false;
        else if (name == "nextInt" && signature == "()I")
        {
          output = {nextBits(32), Kind::INT};
        }
        else if (name == "nextInt" && signature == "(I)I")
        {
          const uint32_t bound = values[1].bits;
          if (!bound || bound > INT32_MAX) [[unlikely]]
            return raiseException("java/lang/IllegalArgumentException");

          uint32_t value;
          if (!(bound & (bound - 1)))
          {
            value = (static_cast<uint64_t>(bound) * nextBits(31)) >> 31;
          }
          else
          {
            uint32_t bits;
            do
            {
              bits = nextBits(31);
              value = bits % bound;
            } while (bits - value + (bound - 1) >= 0x80000000u);
          }
          output = {value, Kind::INT};
        }
        else if (name == "nextBoolean" && signature == "()Z")
        {
          output = {nextBits(1), Kind::INT};
        }
        else if (name == "nextFloat" && signature == "()F")
        {
          const float value = static_cast<float>(nextBits(24)) * (1.0f / 16777216.0f);
          output.kind = Kind::INT;
          std::memcpy(&output.bits, &value, sizeof(value));
        }
        else if ((name == "nextLong" && signature == "()J") || (name == "nextDouble" && signature == "()D"))
        {
          if (_top + 1 > frame.limit) [[unlikely]]
            return false;

          uint64_t result_bits;
          if (name == "nextLong")
          {
            const uint32_t high = nextBits(32);
            const uint32_t low = nextBits(32);
            result_bits = (static_cast<uint64_t>(high - (low >> 31)) << 32) | low;
          }
          else
          {
            const uint32_t high = nextBits(26);
            const uint32_t low = nextBits(27);
            const uint64_t fraction = (static_cast<uint64_t>(high) << 27) | low;
            if (fraction)
            {
              const uint32_t highest = 63u - __builtin_clzll(fraction);
              result_bits = (static_cast<uint64_t>(highest + 970) << 52) |
                  ((fraction << (52 - highest)) & 0x000fffffffffffffULL);
            }
            else
            {
              result_bits = 0;
            }
          }
          setLong(_slots.get() + _top - 1, result_bits);
          if (name == "nextDouble")
            _slots[_top - 1].kind = Kind::DOUBLE_HIGH;
          ++_top;
          return true;
        }
        else if (name == "nextBytes" && signature == "([B)V")
        {
          if (values[1].kind == Kind::NIL) [[unlikely]]
            return raiseException(NULL_POINTER);

          uint32_t length = 0;
          uint8_t* bytes = _heap.bytes(values[1], length);
          if (!bytes) [[unlikely]]
            return false;

          for (uint32_t i = 0; i < length;)
          {
            uint32_t random = nextBits(32);
            for (uint8_t j = 0; j < 4 && i < length; ++j, ++i)
            {
              bytes[i] = random;
              random >>= 8;
            }
          }
        }
        else
        {
          return false;
        }
      }
      else if (owner == INTEGER || owner == SHORT)
      {
        Slot* number = _heap.field(values[0], 0);
        if (!number) [[unlikely]]
          return false;

        if (name == "<init>" && (owner == INTEGER ? signature == "(I)V" : signature == "(S)V"))
          *number = owner == INTEGER ? values[1] : Slot{static_cast<uint32_t>(static_cast<int16_t>(values[1].bits)), Kind::INT};
        else if (((owner == INTEGER && name == "intValue" && signature == "()I") ||
                  (owner == SHORT && name == "shortValue" && signature == "()S")) &&
                 number->kind == Kind::INT)
          output = *number;
        else if (owner == INTEGER && name == "byteValue" && signature == "()B" && number->kind == Kind::INT)
          output = {narrowInteger(number->bits, 'B'), Kind::INT};
        else
          return false;
      }
      else if (!schedule(method, values, output))
      {
        return false;
      }

      _top -= args;
      if (output.kind != Kind::EMPTY)
        _slots[_top++] = output;

      return true;
    }

    const LoadedClass* target = is_static ? (resolved_owner ? resolved_owner : resolve(owner)) :
                                opcode == 0xb7 ? resolve(owner) :
                                                 _heap.classOf(*values);
    MethodCode code;
    const ClassFile* declaring = lookup(target, name, signature, code);
    if (!declaring)
    {
      if (is_static)
      {
        const LoadedClass* base = nativeBase(target);
        if (base && base->name != owner)
          return invoke(frame, opcode, {base->name, name, signature});
      }
      log_e("JME: реалізацію методу %.*s.%.*s %.*s не знайдено",
            static_cast<int>(owner.size()), owner.data(), static_cast<int>(name.size()), name.data(),
            static_cast<int>(signature.size()), signature.data());
      return false;
    }
    if (static_cast<bool>(code.access & 8) != is_static) [[unlikely]]
    {
      log_e("JME: тип виклику методу %.*s не відповідає його оголошенню", static_cast<int>(name.size()), name.data());
      return false;
    }
    return enter(*declaring, name, code, args, result);
  }
}  // namespace pixeler::jme
