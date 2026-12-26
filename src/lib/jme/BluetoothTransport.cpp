#include "config/config.hpp"

#if JME_ENABLED

#include "BluetoothTransport.h"

#include <esp_random.h>

#include <algorithm>
#include <cstring>
#include <utility>

namespace pixeler::jme
{
  static constexpr uint16_t SERVER_PORT{29282};
  static constexpr uint16_t CLIENT_PORT{29283};
  static constexpr uint16_t MTU{512};
  static constexpr uint16_t MIN_MTU{48};
  static constexpr uint16_t HEADER_SIZE{16};
  static constexpr uint8_t QUEUE_SIZE{8};
  static constexpr uint8_t MAX_RETRIES{50};
  static constexpr uint32_t RETRY_MS{100};
  static constexpr uint32_t PING_MS{1000};
  static constexpr uint32_t TIMEOUT_MS{10000};
  static constexpr uint32_t INQUIRY_MS{2000};
  static constexpr uint8_t MAX_DEVICES{16};
  static constexpr uint8_t MAGIC[]{'J', 'B', 'T', 1};

  static constexpr uint8_t L2CAP_UUID[]{0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x10, 0x00,
                                        0x80, 0x00, 0x00, 0x80, 0x5f, 0x9b, 0x34, 0xfb};

  enum class PacketType : uint8_t
  {
    HELLO = 1,
    WELCOME,
    DATA,
    ACK,
    PING,
    PONG,
    CLOSE,
    SERVICE_QUERY,
    SERVICE_RESPONSE,
    INQUIRY,
    INQUIRY_RESPONSE
  };

  struct BluetoothTransport::Packet
  {
    IPAddress address;
    uint16_t port;
    uint16_t length;
    uint8_t bytes[HEADER_SIZE + MTU];
  };

  static uint32_t readWord(const uint8_t* data)
  {
    return (static_cast<uint32_t>(data[0]) << 24) | (static_cast<uint32_t>(data[1]) << 16) |
        (static_cast<uint32_t>(data[2]) << 8) | data[3];
  }

  static void writeWord(uint8_t* data, uint32_t value)
  {
    data[0] = value >> 24;
    data[1] = value >> 16;
    data[2] = value >> 8;
    data[3] = value;
  }

  BluetoothTransport::BluetoothTransport() = default;

  BluetoothTransport::~BluetoothTransport()
  {
    close();
  }

  bool BluetoothTransport::begin(uint16_t port, const uint8_t* service)
  {
    close();
    _send_buffer.reset(new uint8_t[MTU]);
    _wire_buffer.reset(new uint8_t[HEADER_SIZE + MTU]);
    _queue = xQueueCreate(QUEUE_SIZE, sizeof(Packet*));
    if (!_queue) [[unlikely]]
    {
      log_e("JME Bluetooth: не вдалося створити чергу UDP");
      close();
      return false;
    }

    _direct_connect = !service;
    if (service)
      std::copy_n(service, sizeof(_service), _service);
    _retired_session = 0;
    _send_sequence = _receive_sequence = 0;
    _devices.clear();
    _next_device = 0;
    _send_pending = _received_any = false;
    _peer_limited = false;
    _allowed_peer = IPAddress();
    _retries = 0;
    portENTER_CRITICAL(&_callback_lock);
    _closing = false;
    portEXIT_CRITICAL(&_callback_lock);
    _udp.onPacket(onPacket, this);
    if (!_udp.listen(port)) [[unlikely]]
    {
      log_e("JME Bluetooth: не вдалося відкрити UDP-порт %u", static_cast<unsigned>(port));
      close();
      return false;
    }
    return true;
  }

  bool BluetoothTransport::listen(const uint8_t* service, const uint8_t* device, uint16_t receive_mtu, uint16_t transmit_mtu,
                                  bool transmit_required)
  {
    if (receive_mtu < MIN_MTU || receive_mtu > MTU || transmit_mtu < MIN_MTU || transmit_mtu > MTU)
      return false;
    if (!begin(SERVER_PORT, service))
      return false;

    _requested_receive_mtu = receive_mtu;
    _requested_transmit_mtu = transmit_mtu;
    _transmit_required = transmit_required;
    std::copy_n(device, sizeof(_device), _device);
    _state = State::LISTENING;
    return true;
  }

  bool BluetoothTransport::limitPeer(const IPAddress& address)
  {
    if (_state != State::LISTENING || address == IPAddress())
      return false;

    _allowed_peer = address;
    _peer_limited = true;
    return true;
  }

  bool BluetoothTransport::inquire()
  {
    const uint8_t service[16]{};
    if (!begin(CLIENT_PORT, service))
      return false;

    _peer = IPAddress(255, 255, 255, 255);
    _peer_port = SERVER_PORT;
    _session = static_cast<uint32_t>(esp_random());
    if (!_session)
      _session = 1;
    _state = State::INQUIRY;
    _last_send_ms = _inquiry_start_ms = millis();
    sendFrame(static_cast<uint8_t>(PacketType::INQUIRY), 0, nullptr, 0);
    return true;
  }

  bool BluetoothTransport::nextDevice(uint8_t* device, IPAddress& address)
  {
    if (_next_device >= _devices.size())
      return false;

    const Peer& peer = _devices[_next_device++];
    std::copy_n(peer.device, sizeof(peer.device), device);
    address = peer.address;
    return true;
  }

  bool BluetoothTransport::connect(const IPAddress& address, const uint8_t* service, bool wait_for_peer,
                                   uint16_t receive_mtu, uint16_t transmit_mtu, bool transmit_required)
  {
    if (receive_mtu < MIN_MTU || receive_mtu > MTU || transmit_mtu < MIN_MTU || transmit_mtu > MTU)
      return false;
    if (!begin(CLIENT_PORT, service))
      return false;

    _requested_receive_mtu = receive_mtu;
    _requested_transmit_mtu = transmit_mtu;
    _transmit_required = transmit_required;
    _peer = address;
    _peer_port = SERVER_PORT;
    _session = static_cast<uint32_t>(esp_random());
    if (!_session)
      _session = 1;
    _wait_for_peer = wait_for_peer;
    _state = State::CONNECTING;
    _last_send_ms = millis();
    sendHello();
    return true;
  }

  bool BluetoothTransport::search(const IPAddress& address, const uint8_t* service)
  {
    if (!begin(CLIENT_PORT, service))
      return false;

    _peer = address;
    _peer_port = SERVER_PORT;
    _session = static_cast<uint32_t>(esp_random());
    if (!_session)
      _session = 1;
    _state = State::SEARCHING;
    _last_send_ms = millis();
    sendFrame(static_cast<uint8_t>(PacketType::SERVICE_QUERY), 0, _service, sizeof(_service));
    return true;
  }

  void BluetoothTransport::onPacket(void* arg, AsyncUDPPacket& packet)
  {
    auto* self = static_cast<BluetoothTransport*>(arg);
    portENTER_CRITICAL(&self->_callback_lock);
    if (self->_closing)
    {
      portEXIT_CRITICAL(&self->_callback_lock);
      return;
    }
    ++self->_active_callbacks;
    portEXIT_CRITICAL(&self->_callback_lock);

    const size_t length = packet.length();
    if (length >= HEADER_SIZE && length <= HEADER_SIZE + MTU)
    {
      auto* copy = new Packet;
      copy->address = packet.remoteIP();
      copy->port = packet.remotePort();
      copy->length = static_cast<uint16_t>(length);
      std::memcpy(copy->bytes, packet.data(), length);
      if (xQueueSend(self->_queue, &copy, 0) != pdPASS)
        delete copy;
    }

    portENTER_CRITICAL(&self->_callback_lock);
    --self->_active_callbacks;
    portEXIT_CRITICAL(&self->_callback_lock);
  }

  bool BluetoothTransport::sendFrame(uint8_t type, uint32_t sequence, const uint8_t* data, uint16_t length)
  {
    std::copy_n(MAGIC, sizeof(MAGIC), _wire_buffer.get());
    _wire_buffer[4] = type;
    _wire_buffer[5] = _wire_buffer[6] = _wire_buffer[7] = 0;
    writeWord(_wire_buffer.get() + 8, _session);
    writeWord(_wire_buffer.get() + 12, sequence);
    if (length)
      std::memcpy(_wire_buffer.get() + HEADER_SIZE, data, length);
    const size_t size = HEADER_SIZE + length;
    return _udp.writeTo(_wire_buffer.get(), size, _peer, _peer_port) == size;
  }

  void BluetoothTransport::sendHello()
  {
    uint8_t payload[21];
    uint16_t length = _direct_connect ? 0 : sizeof(_service);
    if (length)
      std::copy_n(_service, length, payload);
    if (_requested_receive_mtu != MTU || _transmit_required)
    {
      payload[length++] = _requested_receive_mtu >> 8;
      payload[length++] = _requested_receive_mtu;
      payload[length++] = _requested_transmit_mtu >> 8;
      payload[length++] = _requested_transmit_mtu;
      payload[length++] = _transmit_required;
    }
    sendFrame(static_cast<uint8_t>(PacketType::HELLO), 0, payload, length);
  }

  void BluetoothTransport::sendWelcome()
  {
    const uint8_t payload[]{static_cast<uint8_t>(_requested_receive_mtu >> 8), static_cast<uint8_t>(_requested_receive_mtu),
                            static_cast<uint8_t>(_requested_transmit_mtu >> 8), static_cast<uint8_t>(_requested_transmit_mtu),
                            static_cast<uint8_t>(_transmit_required)};
    sendFrame(static_cast<uint8_t>(PacketType::WELCOME), 0, payload, _extended_welcome ? sizeof(payload) : 0);
  }

  void BluetoothTransport::handlePacket(std::unique_ptr<Packet>& received)
  {
    const Packet& packet = *received;
    const uint8_t* data = packet.bytes;
    if (std::memcmp(data, MAGIC, sizeof(MAGIC)) != 0 || data[5] || data[6] || data[7])
      return;

    const auto type = static_cast<PacketType>(data[4]);
    const uint32_t session = readWord(data + 8);
    const uint32_t sequence = readWord(data + 12);
    const uint16_t length = packet.length - HEADER_SIZE;
    const uint8_t* payload = data + HEADER_SIZE;
    const bool direct = _peer_limited && (length == 0 || length == 5);
    const bool service = (length == sizeof(_service) || length == sizeof(_service) + 5) &&
        std::memcmp(payload, _service, sizeof(_service)) == 0;
    const bool hello = type == PacketType::HELLO && session && !sequence && (direct || service);
    if (_state == State::LISTENING)
    {
      if (_peer_limited && packet.address != _allowed_peer)
        return;

      if (!_peer_limited && type == PacketType::INQUIRY && session && !sequence && !length)
      {
        _peer = packet.address;
        _peer_port = packet.port;
        _session = session;
        sendFrame(static_cast<uint8_t>(PacketType::INQUIRY_RESPONSE), 0, _device, sizeof(_device));
        return;
      }
      if (type == PacketType::SERVICE_QUERY && session && !sequence && length == sizeof(_service))
      {
        _peer = packet.address;
        _peer_port = packet.port;
        _session = session;
        uint8_t response[sizeof(_service) + 1];
        std::copy_n(payload, sizeof(_service), response);
        response[sizeof(_service)] = isL2capUuid(payload) || std::memcmp(payload, _service, sizeof(_service)) == 0;
        sendFrame(static_cast<uint8_t>(PacketType::SERVICE_RESPONSE), 0, response, sizeof(response));
        return;
      }
      if (!hello)
        return;

      const bool extended = length == 5 || length == sizeof(_service) + 5;
      uint16_t peer_receive = MTU;
      uint16_t peer_transmit = MTU;
      bool peer_required = false;
      if (extended)
      {
        const uint8_t* mtu = payload + length - 5;
        peer_receive = (static_cast<uint16_t>(mtu[0]) << 8) | mtu[1];
        peer_transmit = (static_cast<uint16_t>(mtu[2]) << 8) | mtu[3];
        if (peer_receive < MIN_MTU || peer_receive > MTU || peer_transmit < MIN_MTU || peer_transmit > MTU || mtu[4] > 1)
          return;
        peer_required = mtu[4];
      }

      _peer = packet.address;
      _peer_port = packet.port;
      _session = session;
      if ((peer_required && peer_transmit > _requested_receive_mtu) ||
          (_transmit_required && _requested_transmit_mtu > peer_receive))
      {
        log_e("JME Bluetooth: несумісні параметри MTU");
        sendFrame(static_cast<uint8_t>(PacketType::CLOSE), 0, nullptr, 0);
        return;
      }
      if (session == _retired_session)
      {
        sendFrame(static_cast<uint8_t>(PacketType::CLOSE), 0, nullptr, 0);
        return;
      }
      _state = State::CONNECTED;
      _receive_mtu = _requested_receive_mtu;
      _transmit_mtu = std::min(_requested_transmit_mtu, peer_receive);
      _extended_welcome = extended || _requested_receive_mtu != MTU || _transmit_required;
      _last_receive_ms = _last_ping_ms = millis();
      sendWelcome();
      return;
    }

    if (_state == State::INQUIRY)
    {
      if (type != PacketType::INQUIRY_RESPONSE || session != _session || sequence || length != sizeof(_device) ||
          packet.port != SERVER_PORT || _devices.size() >= MAX_DEVICES)
        return;
      for (const Peer& peer : _devices)
        if (peer.address == packet.address && std::memcmp(peer.device, payload, sizeof(peer.device)) == 0)
          return;
      Peer peer{};
      peer.address = packet.address;
      std::copy_n(payload, sizeof(peer.device), peer.device);
      _devices.push_back(peer);
      return;
    }

    if ((_state != State::SEARCHING && _state != State::CONNECTING && _state != State::CONNECTED) || session != _session ||
        packet.address != _peer || packet.port != _peer_port)
      return;

    if (_state == State::SEARCHING)
    {
      if (type == PacketType::SERVICE_RESPONSE && !sequence && length == sizeof(_service) + 1 &&
          std::memcmp(payload, _service, sizeof(_service)) == 0 && payload[sizeof(_service)] <= 1)
        _state = payload[sizeof(_service)] ? State::SERVICE_FOUND : State::SERVICE_NOT_FOUND;
      return;
    }

    if (hello && _state == State::CONNECTED)
    {
      _last_receive_ms = millis();
      sendWelcome();
      return;
    }
    if (type == PacketType::WELCOME && _state == State::CONNECTING && !sequence && (length == 0 || length == 5))
    {
      uint16_t peer_receive = MTU;
      uint16_t peer_transmit = MTU;
      if (length)
      {
        peer_receive = (static_cast<uint16_t>(payload[0]) << 8) | payload[1];
        peer_transmit = (static_cast<uint16_t>(payload[2]) << 8) | payload[3];
        if (peer_receive < MIN_MTU || peer_receive > MTU || peer_transmit < MIN_MTU || peer_transmit > MTU || payload[4] > 1 ||
            (payload[4] && peer_transmit > _requested_receive_mtu) ||
            (_transmit_required && _requested_transmit_mtu > peer_receive))
          return;
      }
      else if (_requested_receive_mtu != MTU || _transmit_required)
        return;

      _receive_mtu = _requested_receive_mtu;
      _transmit_mtu = std::min(_requested_transmit_mtu, peer_receive);
      _state = State::CONNECTED;
      _last_receive_ms = _last_ping_ms = millis();
      return;
    }
    if (type == PacketType::CLOSE && !sequence && !length)
    {
      _state = State::CLOSED;
      return;
    }
    if (_state != State::CONNECTED)
      return;

    if (type == PacketType::DATA)
    {
      if (length > _receive_mtu)
        return;
      if (_received_any && sequence == _receive_sequence)
      {
        _last_receive_ms = millis();
        sendFrame(static_cast<uint8_t>(PacketType::ACK), sequence, nullptr, 0);
      }
      else if (sequence == _receive_sequence + 1 && _received_packets.size() < QUEUE_SIZE)
      {
        _received_packets.push_back(std::move(received));
        _receive_sequence = sequence;
        _received_any = true;
        _last_receive_ms = millis();
        sendFrame(static_cast<uint8_t>(PacketType::ACK), sequence, nullptr, 0);
      }
      return;
    }
    if (length)
      return;
    if (type == PacketType::ACK && _send_pending && sequence == _send_sequence)
      _send_pending = false;
    else if (type == PacketType::PING && !sequence)
      sendFrame(static_cast<uint8_t>(PacketType::PONG), 0, nullptr, 0);
    else if (type != PacketType::PONG || sequence)
      return;
    _last_receive_ms = millis();
  }

  void BluetoothTransport::update()
  {
    if (!_queue)
      return;

    Packet* packet = nullptr;
    for (uint8_t i = 0; i < QUEUE_SIZE && xQueueReceive(_queue, &packet, 0) == pdPASS; ++i)
    {
      std::unique_ptr<Packet> received(packet);
      handlePacket(received);
    }

    const uint32_t now = millis();
    if (_state == State::INQUIRY)
    {
      if (now - _inquiry_start_ms >= INQUIRY_MS)
        _state = State::INQUIRY_COMPLETE;
      else if (now - _last_send_ms >= RETRY_MS)
      {
        _last_send_ms = now;
        sendFrame(static_cast<uint8_t>(PacketType::INQUIRY), 0, nullptr, 0);
      }
      return;
    }
    if ((_state == State::SEARCHING || _state == State::CONNECTING || (_state == State::CONNECTED && _send_pending)) &&
        now - _last_send_ms >= RETRY_MS)
    {
      if ((_state == State::SEARCHING || (_state == State::CONNECTING && !_wait_for_peer)) && _retries >= MAX_RETRIES) [[unlikely]]
      {
        if (_state == State::SEARCHING)
        {
          log_i("JME Bluetooth: пристрій не відповів на запит сервісу");
          _state = State::FAILED;
          return;
        }
        log_e("JME Bluetooth: не вдалося встановити з'єднання з іншим пристроєм");
        _state = State::FAILED;
        return;
      }
      _last_send_ms = now;
      if (_state == State::SEARCHING || _state == State::CONNECTING)
      {
        if (_retries < MAX_RETRIES)
          ++_retries;
        const auto type = _state == State::SEARCHING ? PacketType::SERVICE_QUERY : PacketType::HELLO;
        if (type == PacketType::HELLO)
          sendHello();
        else
          sendFrame(static_cast<uint8_t>(type), 0, _service, sizeof(_service));
      }
      else
        sendFrame(static_cast<uint8_t>(PacketType::DATA), _send_sequence, _send_buffer.get(), _send_length);
    }

    if (_state != State::CONNECTED)
      return;
    if (now - _last_receive_ms >= TIMEOUT_MS) [[unlikely]]
    {
      log_e("JME Bluetooth: з'єднання втрачено");
      _state = State::FAILED;
      return;
    }
    if (now - _last_ping_ms >= PING_MS)
    {
      _last_ping_ms = now;
      sendFrame(static_cast<uint8_t>(PacketType::PING), 0, nullptr, 0);
    }
  }

  bool BluetoothTransport::send(const uint8_t* data, uint16_t length)
  {
    if (_state != State::CONNECTED || _send_pending || length > _transmit_mtu || (length && !data))
      return false;

    if (length)
      std::memcpy(_send_buffer.get(), data, length);
    _send_length = length;
    ++_send_sequence;
    _send_pending = true;
    _retries = 0;
    _last_send_ms = millis();
    sendFrame(static_cast<uint8_t>(PacketType::DATA), _send_sequence, _send_buffer.get(), length);
    return true;
  }

  bool BluetoothTransport::receive(uint8_t* data, uint16_t capacity, uint16_t& length)
  {
    if (_received_packets.empty())
      return false;

    const Packet& packet = *_received_packets.front();
    length = std::min<uint16_t>(capacity, packet.length - HEADER_SIZE);
    if (length)
      std::memcpy(data, packet.bytes + HEADER_SIZE, length);
    _received_packets.erase(_received_packets.begin());
    return true;
  }

  void BluetoothTransport::resumeListening()
  {
    if (_state == State::CONNECTED)
      sendFrame(static_cast<uint8_t>(PacketType::CLOSE), 0, nullptr, 0);

    _received_packets.clear();
    _retired_session = _session;
    _session = 0;
    _send_sequence = _receive_sequence = 0;
    _send_pending = _received_any = false;
    _state = State::LISTENING;
  }

  void BluetoothTransport::close()
  {
    if (_state == State::CONNECTED || _state == State::CONNECTING)
      sendFrame(static_cast<uint8_t>(PacketType::CLOSE), 0, nullptr, 0);
    portENTER_CRITICAL(&_callback_lock);
    _closing = true;
    portEXIT_CRITICAL(&_callback_lock);
    _udp.close();
    while (true)
    {
      portENTER_CRITICAL(&_callback_lock);
      const bool finished = _active_callbacks == 0;
      portEXIT_CRITICAL(&_callback_lock);
      if (finished)
        break;
      delay(1);
    }

    if (_queue)
    {
      Packet* packet = nullptr;
      while (xQueueReceive(_queue, &packet, 0) == pdPASS)
        delete packet;
      vQueueDelete(_queue);
      _queue = nullptr;
    }
    _send_buffer.reset();
    _received_packets.clear();
    _wire_buffer.reset();
    _state = State::CLOSED;
    _send_pending = false;
  }

  BluetoothTransport::State BluetoothTransport::getState() const
  {
    return _state;
  }
  bool BluetoothTransport::isReady() const
  {
    return !_received_packets.empty();
  }
  bool BluetoothTransport::isSendPending() const
  {
    return _send_pending;
  }
  uint32_t BluetoothTransport::getSendSequence() const
  {
    return _send_sequence;
  }
  bool BluetoothTransport::isL2capUuid(const uint8_t* uuid)
  {
    return std::memcmp(uuid, L2CAP_UUID, sizeof(L2CAP_UUID)) == 0;
  }
  uint16_t BluetoothTransport::getReceiveMtu() const
  {
    return _receive_mtu;
  }
  uint16_t BluetoothTransport::getTransmitMtu() const
  {
    return _transmit_mtu;
  }
}  // namespace pixeler::jme

#endif  // JME_ENABLED
