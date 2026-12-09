#include "basissoftware/project_messages.h"

#include <cstdio>
#include <cstring>

#include "freertos/FreeRTOS.h"

#include "basissoftware/mqtt_ota.h"

#ifndef GERNETIX_PROJECT_MESSAGES_ENABLED
#define GERNETIX_PROJECT_MESSAGES_ENABLED 0
#endif

namespace {
struct Slot {
  char payload[GERNETIX_PROJECT_MESSAGE_MAX_BYTES + 1];
  size_t length;
};

portMUX_TYPE messageLock = portMUX_INITIALIZER_UNLOCKED;
Slot queue[GERNETIX_PROJECT_MESSAGE_QUEUE_DEPTH] = {};
size_t head = 0;
size_t count = 0;
unsigned receivedMessages = 0;
unsigned droppedMessages = 0;
unsigned sentMessages = 0;
unsigned failedMessages = 0;
}

bool projectMessageChannelReady() {
#if GERNETIX_PROJECT_MESSAGES_ENABLED
  return mqttProjectMessagesReady();
#else
  return false;
#endif
}

bool projectMessageSend(const char *payload, size_t length) {
#if GERNETIX_PROJECT_MESSAGES_ENABLED
  if (payload == nullptr || length == 0 || length > GERNETIX_PROJECT_MESSAGE_MAX_BYTES) {
    failedMessages += 1;
    return false;
  }
  if (!publishMqttProjectMessage(payload, length)) {
    failedMessages += 1;
    return false;
  }
  sentMessages += 1;
  return true;
#else
  (void)payload;
  (void)length;
  return false;
#endif
}

bool projectMessageEnqueue(const char *payload, size_t length) {
  if (payload == nullptr || length == 0 || length > GERNETIX_PROJECT_MESSAGE_MAX_BYTES) {
    droppedMessages += 1;
    return false;
  }
  portENTER_CRITICAL(&messageLock);
  if (count >= GERNETIX_PROJECT_MESSAGE_QUEUE_DEPTH) {
    droppedMessages += 1;
    portEXIT_CRITICAL(&messageLock);
    return false;
  }
  Slot &slot = queue[(head + count) % GERNETIX_PROJECT_MESSAGE_QUEUE_DEPTH];
  std::memcpy(slot.payload, payload, length);
  slot.payload[length] = '\0';
  slot.length = length;
  count += 1;
  receivedMessages += 1;
  portEXIT_CRITICAL(&messageLock);
  return true;
}

bool projectMessageReceive(char *target, size_t targetSize, size_t *length) {
  if (target == nullptr || targetSize == 0) return false;
  portENTER_CRITICAL(&messageLock);
  if (count == 0) {
    portEXIT_CRITICAL(&messageLock);
    return false;
  }
  const Slot &slot = queue[head];
  if (slot.length + 1 > targetSize) {
    portEXIT_CRITICAL(&messageLock);
    return false;
  }
  std::memcpy(target, slot.payload, slot.length + 1);
  if (length != nullptr) *length = slot.length;
  head = (head + 1) % GERNETIX_PROJECT_MESSAGE_QUEUE_DEPTH;
  count -= 1;
  portEXIT_CRITICAL(&messageLock);
  return true;
}

size_t writeProjectMessageStatusJson(char *target, size_t targetSize) {
  if (target == nullptr || targetSize == 0) return 0;
  const int written = std::snprintf(
      target, targetSize,
      "\"project_messages\":{\"enabled\":%s,\"ready\":%s,\"queued\":%u,\"received\":%u,\"dropped\":%u,\"sent\":%u,\"failed\":%u}",
      GERNETIX_PROJECT_MESSAGES_ENABLED ? "true" : "false", projectMessageChannelReady() ? "true" : "false",
      static_cast<unsigned>(count), receivedMessages, droppedMessages, sentMessages, failedMessages);
  if (written < 0) return 0;
  return static_cast<size_t>(written) < targetSize ? static_cast<size_t>(written) : targetSize - 1;
}
