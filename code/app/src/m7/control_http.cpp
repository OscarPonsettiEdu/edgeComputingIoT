#include "control_http.h"

#include <WiFi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "page.h"

namespace {

WiFiServer gServer(80);
VoidFn gStart = nullptr;
VoidFn gNewer = nullptr;
VoidFn gPower = nullptr;
VoidFn gStop = nullptr;
RawFn gRaw = nullptr;
PrepareFn gPrepare = nullptr;
FullFn gFull = nullptr;
EventsFn gEvents = nullptr;
char gEventsBody[8192];
bool gReboot = false;
bool gPowerAsked = false;

void sendHeaders(WiFiClient& client, int code, const char* reason, const char* type, size_t length) {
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
  client.println();
}

void sendText(WiFiClient& client, int code, const char* reason, const char* body) {
  const size_t length = strlen(body);
  sendHeaders(client, code, reason, "text/plain; charset=utf-8", length);
  client.write(reinterpret_cast<const uint8_t*>(body), length);
}

// Sends every byte, as the logger does: client.write can take only part of
// a buffer, and dropping the rest would cut the file without a sign.
bool writeAll(const uint8_t* data, size_t length, void* context) {
  WiFiClient* client = static_cast<WiFiClient*>(context);
  size_t left = length;
  while (left > 0) {
    const size_t wrote = client->write(data, left);
    if (wrote == 0) {
      return false;
    }
    data += wrote;
    left -= wrote;
  }
  return true;
}

// The whole report goes out through Print, in small pieces.
class ClientOut : public Print {
 public:
  explicit ClientOut(WiFiClient& client) : client_(client) {}
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t* data, size_t length) override {
    if (failed_ || !writeAll(data, length, &client_)) {
      failed_ = true;
      return 0;
    }
    return length;
  }

 private:
  WiFiClient& client_;
  bool failed_ = false;
};

void sendAttachment(WiFiClient& client, const char* type, const char* name, uint32_t sid, long length) {
  client.print("HTTP/1.1 200 OK\r\nContent-Type: ");
  client.print(type);
  client.print("\r\nContent-Disposition: attachment; filename=\"icesense-");
  client.print(static_cast<unsigned long>(sid));
  client.print(name);
  client.print("\"\r\n");
  if (length >= 0) {
    client.print("Content-Length: ");
    client.print(length);
    client.print("\r\n");
  }
  client.print("Connection: close\r\nCache-Control: no-store\r\n\r\n");
}

void sendPage(WiFiClient& client) {
  const char* page = icesPage();
  const size_t length = strlen(page);
  sendHeaders(client, 200, "OK", "text/html; charset=utf-8", length);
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

void drainHeaders(WiFiClient& client) {
  const uint32_t deadline = millis() + 80;
  int lineChars = 0;
  while (millis() < deadline) {
    if (!client.available()) {
      if (!client.connected()) {
        break;
      }
      delay(1);
      continue;
    }
    const char ch = static_cast<char>(client.read());
    if (ch == '\n') {
      if (lineChars == 0) {
        break;
      }
      lineChars = 0;
    } else if (ch != '\r') {
      ++lineChars;
    }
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
  snprintf(dest, length,
           "state=%s\nm4=%d\nm7=1\nsensor=%d\nusb=%d\nlive=%d\nflash=%d\nwhoami=%u\noverflow=%lu\nfed=%lu\nerror=%s\n"
           "raw=%d\nraw_bytes=%lu\nraw_note=%s\nsid=%lu\nwaiting=%d\ntap_end=%d\n",
           snapshot.state != nullptr ? snapshot.state : "ready", snapshot.m4 ? 1 : 0,
           snapshot.sensor ? 1 : 0, snapshot.usb ? 1 : 0, snapshot.live ? 1 : 0, snapshot.flash ? 1 : 0, snapshot.whoami,
           static_cast<unsigned long>(snapshot.overflow), static_cast<unsigned long>(snapshot.fed),
           snapshot.error != nullptr ? snapshot.error : "", snapshot.raw ? 1 : 0,
           static_cast<unsigned long>(snapshot.rawBytes), snapshot.rawNote != nullptr ? snapshot.rawNote : "",
           static_cast<unsigned long>(snapshot.sid), snapshot.waiting ? 1 : 0, snapshot.tapEnd ? 1 : 0);
}

void previewText(const HttpSnapshot& snapshot, char* dest, size_t length) {
  snprintf(dest, length, "ax=%.3f\nay=%.3f\naz=%.3f\ngx=%.2f\ngy=%.2f\ngz=%.2f\n", snapshot.ax,
           snapshot.ay, snapshot.az, snapshot.gx, snapshot.gy, snapshot.gz);
}

}  // namespace

void httpBegin() { gServer.begin(); }

void httpSetHooks(VoidFn startFn, VoidFn newerFn, VoidFn powerFn) {
  gStart = startFn;
  gNewer = newerFn;
  gPower = powerFn;
  (void)gPower;
}

void httpSetStop(VoidFn stopFn) { gStop = stopFn; }

void httpSetEvents(EventsFn eventsFn) { gEvents = eventsFn; }

void httpSetRaw(RawFn rawFn, PrepareFn prepareFn) {
  gRaw = rawFn;
  gPrepare = prepareFn;
}

void httpSetFull(FullFn fullFn) { gFull = fullFn; }

bool httpConsumeReboot() {
  if (!gReboot) {
    return false;
  }
  gReboot = false;
  return true;
}

bool httpConsumePower() {
  if (!gPowerAsked) {
    return false;
  }
  gPowerAsked = false;
  return true;
}

bool httpPoll(const HttpSnapshot& snapshot) {
  WiFiClient client = gServer.accept();
  if (!client) {
    return false;
  }
  client.setTimeout(30);
  char line[160];
  if (!readRequestLine(client, line, sizeof(line))) {
    client.stop();
    return true;
  }
  drainHeaders(client);
  char method[8] = {};
  char target[96] = {};
  sscanf(line, "%7s %95s", method, target);
  char* query = strchr(target, '?');
  int from = 0;
  if (query != nullptr) {
    *query = '\0';
    const char* at = strstr(query + 1, "from=");
    if (at != nullptr) {
      from = atoi(at + 5);
    }
  }
  const bool post = strcmp(method, "POST") == 0;
  const bool get = strcmp(method, "GET") == 0;
  if (!post && !get) {
    sendText(client, 405, "Method Not Allowed", "use GET or POST");
  } else if (strcmp(target, "/") == 0 && get) {
    sendPage(client);
  } else if (strcmp(target, "/status") == 0 && get) {
    char body[320];
    statusText(snapshot, body, sizeof(body));
    sendText(client, 200, "OK", body);
  } else if (strcmp(target, "/preview") == 0 && get) {
    char body[160];
    previewText(snapshot, body, sizeof(body));
    sendText(client, 200, "OK", body);
  } else if (strcmp(target, "/report") == 0 && get) {
    const char* json = snapshot.reportJson != nullptr ? snapshot.reportJson : "{}";
    sendText(client, 200, "OK", json);
  } else if (strcmp(target, "/events") == 0 && get) {
    if (gEvents == nullptr) {
      sendText(client, 200, "OK", "{\"total\":0,\"ev\":[]}");
    } else {
      gEvents(from, gEventsBody, sizeof(gEventsBody));
      sendText(client, 200, "OK", gEventsBody);
    }
  } else if (strcmp(target, "/start") == 0 && post) {
    if (gStart != nullptr) {
      gStart();
    }
    sendText(client, 200, "OK",
             !snapshot.live ? "Wi-Fi turns off, three toe taps on the ice start the training"
             : snapshot.usb ? "Training started"
                            : "Three toe taps on the ice start the training");
  } else if (strcmp(target, "/new") == 0 && post) {
    if (gNewer != nullptr) {
      gNewer();
    }
    sendText(client, 200, "OK",
             !snapshot.live ? "Wi-Fi turns off, three toe taps on the ice start the training"
             : snapshot.usb ? "Training started"
                            : "Three toe taps on the ice start the training");
  } else if (strcmp(target, "/stop") == 0 && post) {
    if (gStop != nullptr) {
      gStop();
    }
    sendText(client, 200, "OK", "Training stopped");
  } else if (strcmp(target, "/reboot") == 0 && post) {
    sendText(client, 200, "OK", "rebooting");
    gReboot = true;
  } else if (strcmp(target, "/poweroff") == 0 && post) {
    sendText(client, 200, "OK", "powering off");
    gPowerAsked = true;
  } else if (strcmp(target, "/raw") == 0 && get) {
    if (!snapshot.raw || gRaw == nullptr) {
      sendText(client, 409, "Conflict", "raw log is off: flash with raw");
    } else if (strcmp(snapshot.state, "training") == 0) {
      sendText(client, 409, "Conflict", "the raw log is ready when the training ends");
    } else if (snapshot.rawBytes <= 64) {
      sendText(client, 409, "Conflict", "no raw log yet");
    } else if (gPrepare != nullptr && !gPrepare()) {
      sendText(client, 409, "Conflict", "raw log is not mounted");
    } else {
      sendAttachment(client, "application/octet-stream", "-raw.bin", snapshot.sid,
                     static_cast<long>(snapshot.rawBytes));
      gRaw(writeAll, &client);
    }
  } else if (strcmp(target, "/report.json") == 0 && get) {
    if (gFull == nullptr) {
      sendText(client, 409, "Conflict", "no report");
    } else {
      // The length is not known before the events are read from flash: the
      // file ends when the connection closes.
      sendAttachment(client, "application/json", "-report.json", snapshot.sid, -1);
      ClientOut out(client);
      gFull(out);
    }
  } else {
    sendText(client, 404, "Not Found", "not found");
  }
  client.stop();
  return true;
}
