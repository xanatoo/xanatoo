// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#include "speech_synthesis.hpp"

#if defined(__ANDROID__)
#include "xanatoo/sdl.hpp"
#include <jni.h>
#elif defined(__linux__)
#include "forum_common.hpp"
#include "xanatoo/json_dom.hpp"
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace xanatoo {
namespace {
[[maybe_unused]] constexpr size_t kMaxReply = 16 * 1024 * 1024;

#if defined(__linux__) && !defined(__ANDROID__)
struct PiperConnection {
  int fd = -1;
  const std::atomic<bool>& cancel;
  const std::chrono::steady_clock::time_point deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(30);

  ~PiperConnection() { if (fd >= 0) close(fd); }

  bool wait(short events) const {
    pollfd p{fd, events, 0};
    while (!cancel.load() && std::chrono::steady_clock::now() < deadline) {
      const int n = poll(&p, 1, 100);
      if (n > 0) return (p.revents & events) != 0;
      if (n < 0 && errno != EINTR) return false;
    }
    return false;
  }

  bool connect_to(const char* path) {
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (std::strlen(path) >= sizeof(address.sun_path)) return false;
    std::strcpy(address.sun_path, path);
    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0) return false;
    if (connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0)
      return true;
    if (errno != EINPROGRESS || !wait(POLLOUT)) return false;
    int error = 0;
    socklen_t size = sizeof(error);
    return getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0 && error == 0;
  }

  bool transfer(char* data, size_t size, bool writing) const {
    while (size > 0 && wait(writing ? POLLOUT : POLLIN)) {
      const ssize_t n = writing ? send(fd, data, size, MSG_NOSIGNAL)
                                : recv(fd, data, size, 0);
      if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
      if (n <= 0) return false;
      data += n;
      size -= static_cast<size_t>(n);
    }
    return size == 0;
  }

  bool send_request(std::string body) const {
    const uint32_t size = htonl(static_cast<uint32_t>(body.size()));
    std::string frame(reinterpret_cast<const char*>(&size), sizeof(size));
    frame += body;
    return transfer(frame.data(), frame.size(), true);
  }

  std::optional<Json> receive() const {
    uint32_t size = 0;
    if (!transfer(reinterpret_cast<char*>(&size), sizeof(size), false)) return {};
    size = ntohl(size);
    if (size == 0 || size > kMaxReply) return {};
    std::string body(size, '\0');
    if (!transfer(body.data(), body.size(), false)) return {};
    return json_parse(body);
  }
};

std::vector<uint8_t> decode_audio(std::string_view data) {
  constexpr std::string_view alphabet =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  if (data.size() % 4 != 0) return {};
  std::vector<uint8_t> bytes;
  bytes.reserve(data.size() / 4 * 3);
  uint32_t bits = 0;
  unsigned count = 0;
  for (char c : data) {
    if (c == '=') break;
    const auto digit = alphabet.find(c);
    if (digit == alphabet.npos) return {};
    bits = (bits << 6) | static_cast<uint32_t>(digit);
    count += 6;
    if (count >= 8) {
      count -= 8;
      bytes.push_back(static_cast<uint8_t>(bits >> count));
    }
  }
  return bytes;
}
#endif
}  // namespace

std::vector<uint8_t> synthesize_speech(const std::string& text,
                                       const std::atomic<bool>& cancel,
                                       std::string& error) {
  if (cancel.load()) return {};
#if defined(__ANDROID__)
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto activity = env ? static_cast<jobject>(SDL_GetAndroidActivity()) : nullptr;
#else
  auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
  auto activity = env ? static_cast<jobject>(SDL_AndroidGetActivity()) : nullptr;
#endif
  error = "Android speech failed. Check the system speech engine and voice.";
  if (!env || !activity) return {};
  jclass cls = env->GetObjectClass(activity);
  jmethodID method = cls ? env->GetMethodID(cls, "synthesizeSpeech", "(J[B)[B")
                         : nullptr;
  auto input = method ? env->NewByteArray(static_cast<jsize>(text.size())) : nullptr;
  if (input)
    env->SetByteArrayRegion(input, 0, static_cast<jsize>(text.size()),
                            reinterpret_cast<const jbyte*>(text.data()));
  jbyteArray output = nullptr;
  static std::atomic<jlong> sequence{0};
  const jlong id = ++sequence;
  if (input && !env->ExceptionCheck() && !cancel.load())
    output = static_cast<jbyteArray>(env->CallObjectMethod(activity, method, id, input));
  std::vector<uint8_t> bytes;
  if (!env->ExceptionCheck() && output && !cancel.load()) {
    const jsize size = env->GetArrayLength(output);
    if (size > 0 && static_cast<size_t>(size) <= kMaxReply) {
      bytes.resize(static_cast<size_t>(size));
      env->GetByteArrayRegion(output, 0, size, reinterpret_cast<jbyte*>(bytes.data()));
    }
  }
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    bytes.clear();
  }
  env->DeleteLocalRef(output);
  env->DeleteLocalRef(input);
  env->DeleteLocalRef(cls);
  env->DeleteLocalRef(activity);
  if (!bytes.empty()) error.clear();
  return bytes;
#elif defined(__linux__)
  const char* path = std::getenv("TEXT2SPRECH_PIPER_SOCKET");
  if (!path || !*path) path = "/tmp/text2sprech-piper.sock";
  PiperConnection piper{.cancel = cancel};
  if (!piper.connect_to(path)) {
    error = std::string("Cannot connect to Piper at ") + path;
    return {};
  }
  const auto ready = piper.receive();
  error = "Invalid or incomplete reply from Piper";
  if (!ready || json_string(json_get(*ready, "type")) != "ready") return {};
  const auto* audio = json_get(*ready, "audio");
  const auto warning = json_string(json_get(*ready, "warning"));
  if (!audio || !audio->b || !warning.empty()) {
    error = warning.empty() ? "Piper has no speech voice" : warning;
    return {};
  }
  if (!piper.send_request(R"({"type":"speak","id":1,"text":)" +
                          forum::json_quote(text) + "}")) return {};
  const auto reply = piper.receive();
  if (!reply) return {};
  const auto type = json_string(json_get(*reply, "type"));
  const auto* id = json_get(*reply, "id");
  if (!id || id->type != Json::Type::Number || id->n != 1) return {};
  if (type == "error") {
    const auto message = json_string(json_get(*reply, "message"));
    error = message.empty() ? "Piper could not synthesize speech" : message;
    return {};
  }
  if (type != "audio" || json_string(json_get(*reply, "format")) != "wav") return {};
  const auto* data = json_get(*reply, "data");
  auto bytes = data && data->type == Json::Type::String ? decode_audio(data->s)
                                                       : std::vector<uint8_t>{};
  if (!bytes.empty()) error.clear();
  return bytes;
#else
  (void)text;
  error = "Text to speech is available on Linux and Android";
  return {};
#endif
}
}  // namespace xanatoo
