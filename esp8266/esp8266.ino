#include <DNSServer.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>

const char *ssid = "Soft_AP";
const char *password = "12345678";

DNSServer dnsServer;
IPAddress apIP(192, 168, 4, 1);

ESP8266WebServer server(80);

void handleFileServer() {
  String path = server.uri();

  // 1. Обработка корня (mapping / to /index.html)
  if (path == "/") {
    path = "/index.html";
  }

  // 2. Пытаемся открыть файл
  File f = LittleFS.open(path, "r");
  if (!f) {
    // 3. Если файла нет — делаем редирект для Captive Portal
    server.sendHeader("Location", "http://192.168.4.1", true);
    server.send(302, "text/plain", "");
    return;
  }

  // 4. Если файл есть — определяем MIME-тип
  String contentType = "application/octet-stream";
  if (path.endsWith(".html") || path.endsWith(".htm")) contentType = "text/html";
  else if (path.endsWith(".css")) contentType = "text/css";
  else if (path.endsWith(".js")) contentType = "application/javascript";
  else if (path.endsWith(".json")) contentType = "application/json";
  else if (path.endsWith(".png")) contentType = "image/png";
  else if (path.endsWith(".jpg") || path.endsWith(".jpeg")) contentType = "image/jpeg";
  else if (path.endsWith(".svg")) contentType = "image/svg+xml";
  else if (path.endsWith(".ico")) contentType = "image/x-icon";

  server.streamFile(f, contentType);
  f.close();
}
File uploadFile;
String uploadPath;

void handleUpload() {
  HTTPUpload &up = server.upload();

  if (up.status == UPLOAD_FILE_START) {
    // Sanitize: keep only the filename, reject path traversal
    String name = up.filename;
    int slash = name.lastIndexOf('/');
    if (slash >= 0)
      name = name.substring(slash + 1);
    if (name.length() == 0 || name.indexOf("..") >= 0) {
      uploadFile = File();
      return;
    }
    uploadPath = "/" + name;
    uploadFile = LittleFS.open(uploadPath, "w");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (uploadFile)
      uploadFile.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    if (uploadFile)
      uploadFile.close();
  }
}

void handleUploadDone() {
  if (uploadPath.length() == 0) {
    server.send(400, "text/plain", "upload failed (bad filename)");
    return;
  }
  server.send(200, "text/plain", "uploaded: " + uploadPath);
  uploadPath = "";
}

void handleSend() {
  if (server.hasArg("plain")) {
    String message = server.arg("plain");

    // Обработка специальных команд без задержек на посимвольный ввод
    if (message == "[CTRL_ALT_DEL]") {
      // Отправляем маркер для Arduino
      Serial.print("[CTRL_ALT_DEL]");
    } else if (message == "[WIN_T]") {
      // Отправляем маркер для Arduino
      Serial.print("[WIN_T]");
    } else {
      // Обычная отправка текста
      for (unsigned int i = 0; i < message.length(); i++) {
        Serial.print(message[i]);
        delay(5);
      }
    }
  }
  server.send(200, "text/plain", "OK");
}

void handleDiag() {
  FSInfo fs_info;
  LittleFS.info(fs_info);

  String out;
  out.reserve(512);

  // Память
  out += "Free heap: ";
  out += String(ESP.getFreeHeap());
  out += " bytes\n";

  out += "Heap fragmentation: ";
  out += String(ESP.getHeapFragmentation());
  out += " %\n";

  out += "Max free block: ";
  out += String(ESP.getMaxFreeBlockSize());
  out += " bytes\n";

  out += "Sketch size: ";
  out += String(ESP.getSketchSize());
  out += " bytes\n";

  out += "Free sketch space: ";
  out += String(ESP.getFreeSketchSpace());
  out += " bytes\n";

  out += "Chip ID: ";
  out += String(ESP.getChipId(), HEX);
  out += "\n";

  out += "CPU freq: ";
  out += String(ESP.getCpuFreqMHz());
  out += " MHz\n";

  // LittleFS
  out += "\nLittleFS\n";
  out += "--------\n";

  out += "Total: ";
  out += String(fs_info.totalBytes);
  out += " bytes\n";

  out += "Used: ";
  out += String(fs_info.usedBytes);
  out += " bytes\n";

  out += "Free: ";
  out += String(fs_info.totalBytes - fs_info.usedBytes);
  out += " bytes\n";

  // WiFi
  out += "\nWiFi\n";
  out += "--------\n";
  out += "Station count: ";
  out += String(WiFi.softAPgetStationNum());
  out += "\n";

  server.send(200, "text/plain; charset=utf-8", out);
}

void handleList() {
  String out;
  Dir dir = LittleFS.openDir("/");
  while (dir.next()) {
    out += dir.fileName();
    out += " ";
    out += String(dir.fileSize());
    out += "\n";
  }
  server.send(200, "text/plain", out);
}

void handleNotFound() {
  server.sendHeader("Location", "http://192.168.4.1", true);
  server.send(302, "text/plain", "");
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);
  Serial.begin(9600);

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(ssid, password);

  // DNS-сервер перенаправляет все домены (*) на IP платы
  dnsServer.start(53, "*", apIP);

  if (!LittleFS.begin()) {
    Serial.println("LittleFS mount failed!");
  }


  server.on("/send", HTTP_POST, handleSend);
  server.on("/upload", HTTP_POST, handleUploadDone, handleUpload);
  server.on("/list", HTTP_GET, handleList);
  server.on("/diag", handleDiag);
  server.onNotFound(handleFileServer);
  server.begin();

  digitalWrite(LED_BUILTIN, LOW);
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
  digitalWrite(LED_BUILTIN, LOW);
  delay(1);
}
