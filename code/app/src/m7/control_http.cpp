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
ReadFn gRead = nullptr;
PrepareFn gPrepare = nullptr;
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
           "raw=%d\nraw_bytes=%lu\nwaiting=%d\ntap_end=%d\n",
           snapshot.state != nullptr ? snapshot.state : "ready", snapshot.m4 ? 1 : 0,
           snapshot.sensor ? 1 : 0, snapshot.usb ? 1 : 0, snapshot.live ? 1 : 0, snapshot.flash ? 1 : 0, snapshot.whoami,
           static_cast<unsigned long>(snapshot.overflow), static_cast<unsigned long>(snapshot.fed),
           snapshot.error != nullptr ? snapshot.error : "", snapshot.raw ? 1 : 0,
           static_cast<unsigned long>(snapshot.rawBytes), snapshot.waiting ? 1 : 0, snapshot.tapEnd ? 1 : 0);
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

void httpSetRaw(ReadFn readFn, PrepareFn prepareFn) {
  gRead = readFn;
  gPrepare = prepareFn;
}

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
             snapshot.usb ? "Training started"
             : snapshot.live ? "Three toe taps on the ice start the training"
                             : "Wi-Fi turns off, three toe taps on the ice start the training");
  } else if (strcmp(target, "/new") == 0 && post) {
    if (gNewer != nullptr) {
      gNewer();
    }
    sendText(client, 200, "OK",
             snapshot.usb ? "Training started"
             : snapshot.live ? "Three toe taps on the ice start the training"
                             : "Wi-Fi turns off, three toe taps on the ice start the training");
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
    if (!snapshot.raw || snapshot.rawBytes == 0 || gRead == nullptr) {
      sendText(client, 409, "Conflict", "raw log is off");
    } else if (gPrepare != nullptr && !gPrepare()) {
      sendText(client, 409, "Conflict", "raw log is not mounted");
    } else {
      client.print("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n");
      client.print("Content-Disposition: attachment; filename=\"session.bin\"\r\nContent-Length: ");
      client.print(snapshot.rawBytes);
      client.print("\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n");
      uint8_t chunk[512];
      uint32_t offset = 0;
      while (offset < snapshot.rawBytes) {
        const int got = gRead(offset, chunk, sizeof(chunk));
        if (got <= 0) {
          break;
        }
        client.write(chunk, static_cast<size_t>(got));
        offset += static_cast<uint32_t>(got);
      }
    }
  } else {
    sendText(client, 404, "Not Found", "not found");
  }
  client.stop();
  return true;
}
