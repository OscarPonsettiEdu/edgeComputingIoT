#include "control_http.h"

#include <WiFi.h>
#include <stdio.h>
#include <string.h>

#include "page.h"

namespace {

WiFiServer gServer(80);
StartFn gStart = nullptr;
StopFn gStop = nullptr;
DeleteFn gDelete = nullptr;
FileBytesFn gFileBytes = nullptr;
ReadFn gRead = nullptr;
bool gRebootRequested = false;

struct StreamCtx {
  WiFiClient* client;
};

bool writeAll(const uint8_t* data, size_t length, void* context) {
  WiFiClient* client = static_cast<StreamCtx*>(context)->client;
  const uint8_t* cursor = data;
  size_t left = length;
  while (left > 0) {
    const size_t wrote = client->write(cursor, left);
    if (wrote == 0) {
      return false;
    }
    cursor += wrote;
    left -= wrote;
  }
  return true;
}

void sendHeaders(WiFiClient& client, int code, const char* reason, const char* type, size_t length,
                 const char* extra) {
  client.print("HTTP/1.1 ");
  client.print(code);
  client.print(' ');
  client.println(reason);
  client.print("Content-Type: ");
  client.println(type);
  client.print("Content-Length: ");
  client.println(static_cast<unsigned long>(length));
  client.println("Connection: close");
  client.println("Cache-Control: no-store");
  if (extra != nullptr) {
    client.println(extra);
  }
  client.println();
}

void sendText(WiFiClient& client, int code, const char* reason, const char* body) {
  const size_t length = strlen(body);
  sendHeaders(client, code, reason, "text/plain; charset=utf-8", length, nullptr);
  client.write(reinterpret_cast<const uint8_t*>(body), length);
}

void sendPage(WiFiClient& client) {
  const char* page = icesPage();
  const size_t length = strlen(page);
  sendHeaders(client, 200, "OK", "text/html; charset=utf-8", length, nullptr);
  size_t left = length;
  const char* cursor = page;
  while (left > 0) {
    const size_t chunk = left > 512 ? 512 : left;
    const size_t wrote = client.write(reinterpret_cast<const uint8_t*>(cursor), chunk);
    if (wrote == 0) {
      break;
    }
    cursor += wrote;
    left -= wrote;
  }
}

bool readRequestLine(WiFiClient& client, char* line, size_t length) {
  const uint32_t deadline = millis() + 400;
  size_t used = 0;
  while (millis() < deadline && used + 1 < length) {
    if (!client.available()) {
      if (!client.connected()) {
        break;
      }
      delay(1);
      continue;
    }
    const char ch = static_cast<char>(client.read());
    if (ch == '\n') {
      break;
    }
    if (ch != '\r') {
      line[used++] = ch;
    }
  }
  line[used] = '\0';
  return used > 0;
}

void statusText(const HttpSnapshot& snapshot, char* dest, size_t length) {
  const uint16_t odr = snapshot.odrHz == 0 ? 1000 : snapshot.odrHz;
  const uint32_t remaining =
      odr == 0 ? 0 : static_cast<uint32_t>(snapshot.freeBytes / (12ull * odr));
  // newlib-nano has no %llu. A 64-bit specifier shifts every later field,
  // so "up" was printing the partition size (7340032 s ≈ 2038 h).
  snprintf(dest, length,
           "sensor=%d\nwhoami=%u\nmounted=%d\nerror=%s\nlogging=%d\nstopping=%d\nready=%d\nodr=%u\n"
           "samples=%lu\noverflow=%lu\nfree=%lu\ntotal=%lu\nfile=%lu\nremaining_s=%lu\n"
           "up=%lu\nsynthetic=%d\nexists=%d\nm4=%d\n",
           snapshot.sensorOk ? 1 : 0, snapshot.whoami, snapshot.mounted ? 1 : 0,
           snapshot.mountError != nullptr ? snapshot.mountError : "", snapshot.logging ? 1 : 0,
           snapshot.stopping ? 1 : 0, snapshot.fileReady ? 1 : 0, odr,
           static_cast<unsigned long>(snapshot.samples),
           static_cast<unsigned long>(snapshot.overflow),
           static_cast<unsigned long>(snapshot.freeBytes),
           static_cast<unsigned long>(snapshot.totalBytes),
           static_cast<unsigned long>(snapshot.fileBytes), static_cast<unsigned long>(remaining),
           static_cast<unsigned long>(millis() / 1000), snapshot.synthetic ? 1 : 0,
           snapshot.filePresent ? 1 : 0, snapshot.m4Up ? 1 : 0);
}

void previewText(const HttpSnapshot& snapshot, char* dest, size_t length) {
  snprintf(dest, length, "ax=%.3f\nay=%.3f\naz=%.3f\ngx=%.2f\ngy=%.2f\ngz=%.2f\n", snapshot.ax,
           snapshot.ay, snapshot.az, snapshot.gx, snapshot.gy, snapshot.gz);
}

uint16_t queryHz(const char* query) {
  const char* key = strstr(query, "hz=");
  if (key == nullptr) {
    return 0;
  }
  return static_cast<uint16_t>(atoi(key + 3));
}

void sendDownload(WiFiClient& client) {
  const uint32_t size = gFileBytes != nullptr ? gFileBytes() : 0;
  char extra[80];
  snprintf(extra, sizeof(extra), "Content-Disposition: attachment; filename=\"session.bin\"");
  client.print("HTTP/1.1 200 OK\r\n");
  client.print("Content-Type: application/octet-stream\r\n");
  client.print(extra);
  client.print("\r\nContent-Length: ");
  client.print(size);
  client.print("\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n");
  uint8_t chunk[1024];
  uint32_t offset = 0;
  while (offset < size) {
    if (gRead == nullptr) {
      break;
    }
    const int got = gRead(offset, chunk, sizeof(chunk));
    StreamCtx ctx{&client};
    if (got <= 0 || !writeAll(chunk, static_cast<size_t>(got), &ctx)) {
      break;
    }
    offset += static_cast<uint32_t>(got);
  }
}

}  // namespace

void httpBegin() { gServer.begin(); }

bool httpConsumeReboot() {
  if (!gRebootRequested) {
    return false;
  }
  gRebootRequested = false;
  return true;
}

void httpSetHooks(StartFn startFn, StopFn stopFn) {
  gStart = startFn;
  gStop = stopFn;
}

void httpSetStorage(DeleteFn deleteFn, FileBytesFn bytesFn, ReadFn readFn) {
  gDelete = deleteFn;
  gFileBytes = bytesFn;
  gRead = readFn;
}

bool httpPoll(const HttpSnapshot& snapshot) {
  WiFiClient client = gServer.accept();
  if (!client) {
    return false;
  }
  client.setTimeout(30);
  char line[160];
  if (!readRequestLine(client, line, sizeof(line))) {
    Serial.println("http client without a request");
    client.stop();
    return true;
  }
  char method[8] = {};
  char target[96] = {};
  sscanf(line, "%7s %95s", method, target);
  char* query = strchr(target, '?');
  if (query != nullptr) {
    *query = '\0';
    ++query;
  } else {
    query = target + strlen(target);
  }

  // Preview and status arrive several times a second. Printing them on USB
  // fills the serial buffer and stalls this thread, so the phone stops
  // getting answers.
  if (strcmp(target, "/preview") != 0 && strcmp(target, "/status") != 0) {
    Serial.print("http ");
    Serial.println(line);
  }

  if (strcmp(method, "GET") != 0) {
    sendText(client, 405, "Method Not Allowed", "GET only");
  } else if (strcmp(target, "/") == 0) {
    sendPage(client);
  } else if (strcmp(target, "/status") == 0) {
    char body[512];
    statusText(snapshot, body, sizeof(body));
    sendText(client, 200, "OK", body);
  } else if (strcmp(target, "/preview") == 0) {
    char body[160];
    previewText(snapshot, body, sizeof(body));
    sendText(client, 200, "OK", body);
  } else if (strcmp(target, "/start") == 0) {
    char error[96] = "start rejected";
    const uint16_t hz = queryHz(query);
    if (gStart != nullptr && gStart(hz, error, sizeof(error))) {
      sendText(client, 200, "OK", "session started");
    } else {
      sendText(client, 409, "Conflict", error);
    }
  } else if (strcmp(target, "/stop") == 0) {
    if (gStop != nullptr) {
      gStop();
    }
    sendText(client, 200, "OK", "session stopped");
  } else if (strcmp(target, "/delete") == 0) {
    if (snapshot.logging) {
      sendText(client, 409, "Conflict", "session in progress");
    } else if (gDelete != nullptr && gDelete()) {
      sendText(client, 200, "OK", "file removed");
    } else {
      sendText(client, 409, "Conflict", "file not removed");
    }
  } else if (strcmp(target, "/reboot") == 0) {
    if (gStop != nullptr) {
      gStop();
    }
    sendText(client, 200, "OK", "rebooting");
    gRebootRequested = true;
  } else if (strcmp(target, "/session.bin") == 0) {
    if (snapshot.logging || !snapshot.fileReady) {
      sendText(client, 409, "Conflict", "download only when the session is stopped");
    } else {
      sendDownload(client);
    }
  } else {
    sendText(client, 404, "Not Found", "not found");
  }

  client.stop();
  return true;
}
