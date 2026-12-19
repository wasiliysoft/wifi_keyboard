#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>

const char *ssid = "Soft_AP";
const char *password = "12345678";

DNSServer dnsServer;
IPAddress apIP(192, 168, 4, 1);

ESP8266WebServer server(80);

void handleRoot() {
  if (!LittleFS.exists("/index.html")) {
    server.send(404, "text/plain", "index.html not uploaded. Use: curl -F \"file=@index.html\" http://192.168.4.1/upload");
    return;
  }
  File f = LittleFS.open("/index.html", "r");
  server.streamFile(f, "text/html");
  f.close();
}

File uploadFile;
void handleUpload() {

  HTTPUpload &up = server.upload();

  if (up.status == UPLOAD_FILE_START) {
    // Принимаем только index.html, остальное игнорируем
    if (up.filename != "index.html") {
      uploadFile = File();
      return;
    }
    uploadFile = LittleFS.open("/index.html", "w");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (uploadFile) uploadFile.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    if (uploadFile) uploadFile.close();
  }
}

void handleUploadDone() {
  server.send(200, "text/plain", "uploaded");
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

  server.on("/", handleRoot);
  server.on("/send", HTTP_POST, handleSend);
  server.on("/upload", HTTP_POST, handleUploadDone, handleUpload);
  server.on("/diag", handleDiag);
  server.onNotFound(handleNotFound);
  server.begin();

  digitalWrite(LED_BUILTIN, LOW);
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
  digitalWrite(LED_BUILTIN, LOW);
  delay(1);
}
