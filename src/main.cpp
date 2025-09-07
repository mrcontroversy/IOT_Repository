#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <string.h>

// WiFi credentials
const char* ssid = "Wokwi-GUEST";  // Default Wokwi, kosongkan password
const char* password = "";

// MQTT (HiveMQ public broker)
const char* mqtt_server = "broker.hivemq.com";
WiFiClient espClient;
PubSubClient client(espClient);
const char* start_topic = "esp/game/start";
const char* answer_topic = "esp/game/answer";
const char* status_topic = "esp/game/status";

// LED pins
const int LED_Chance[] = {14, 12};  // Merah
const int LED_Ans[] = {32, 33, 25}; // Hijau

// Variabel logika kedip LED
unsigned long previousMillis = 0;
const long currentInterval = 1000;
long minBlink = 100;  // Minimum blink 100ms
long maxBlink = 1000;

// Variabel timer
const long timerDuration = 10000;  // 10 detik
unsigned long startTimer;

// Fungsi prototype (deklarasi sebelum definisi)
long BlinkInterval(long remainingTime);
void handleAnswer();
void publishStatus();
void endGame();
void reconnect();

// Pertanyaan dan jawaban
const char* Questions[] = {
  "Apa kata kunci untuk membuka pintu rahasia?",
  "Siapa nama tengah dari Umar?",
  "Siapa nama adik Umar?"
};
const char* KeyAns[] = {"Password", "Umir", "Sabira"};
char UserAns[20];
int ChanceCount = 0;
int AnsCount = 0;
int CorrectCount = 0;
bool gameOver = false;
bool gameStarted = false;

// Callback MQTT
void callback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  message.trim();
  Serial.print("Received on ");
  Serial.print(topic);
  Serial.print(": ");
  Serial.println(message);

  if (String(topic) == start_topic) {
    if (message == "start") {
      gameStarted = true;
      startTimer = millis();
      AnsCount = 0;
      ChanceCount = 0;
      CorrectCount = 0;
      gameOver = false;
      Serial.println("Game started via MQTT!");
      for (int i = 0; i < 2; i++) digitalWrite(LED_Chance[i], LOW);
      for (int i = 0; i < 3; i++) digitalWrite(LED_Ans[i], LOW);
      publishStatus();
    }
  } else if (String(topic) == answer_topic && gameStarted && !gameOver) {
    if (message.length() == 0) {
      Serial.println("Empty answer ignored");
      return;
    }
    strncpy(UserAns, message.c_str(), sizeof(UserAns) - 1);
    UserAns[sizeof(UserAns) - 1] = '\0';
    Serial.print("Processing answer: ");
    Serial.println(UserAns);
    handleAnswer();
  }
}

// Definisi fungsi
long BlinkInterval(long remainingTime) {
  return (remainingTime * (maxBlink - minBlink)) / timerDuration + minBlink;
}

void handleAnswer() {
  if (strcmp(UserAns, KeyAns[AnsCount]) == 0) {
    Serial.println("Jawaban benar!");
    digitalWrite(LED_Ans[AnsCount], HIGH);
    if (digitalRead(LED_Chance[ChanceCount]) == HIGH && ChanceCount < 2) {
      digitalWrite(LED_Chance[ChanceCount], LOW);
    }
    AnsCount++;
    CorrectCount++;
    startTimer = millis();
    if (AnsCount < 3) {
      Serial.print("Pertanyaan selanjutnya: ");
      Serial.println(Questions[AnsCount]);
    } else {
      endGame();
    }
  } else {
    Serial.println("Jawaban salah!");
    digitalWrite(LED_Chance[ChanceCount], HIGH);
    ChanceCount++;
    startTimer = millis();
    if (ChanceCount >= 2) {
      Serial.println("Game Over! Dua lampu merah nyala.");
      endGame();
    } else {
      if (AnsCount < 2) {
        AnsCount++;
        Serial.print("Pertanyaan selanjutnya: ");
        Serial.println(Questions[AnsCount]);
      } else {
        Serial.print("Tetap di soal terakhir: ");
        Serial.println(Questions[AnsCount]);
      }
    }
  }
  publishStatus();
}

void publishStatus() {
  String status = "{";
  status += "\"question\":\"" + String(AnsCount < 3 ? Questions[AnsCount] : "") + "\",";
  status += "\"correct_count\":" + String(CorrectCount) + ",";
  status += "\"chance_count\":" + String(ChanceCount) + ",";
  status += "\"led_green\":[" + String(digitalRead(LED_Ans[0])) + "," + String(digitalRead(LED_Ans[1])) + "," + String(digitalRead(LED_Ans[2])) + "],";
  status += "\"led_red\":[" + String(digitalRead(LED_Chance[0])) + "," + String(digitalRead(LED_Chance[1])) + "],";
  long elapsed = millis() - startTimer;
  long remaining = (gameStarted && !gameOver) ? max(0L, timerDuration - elapsed) : 0;  // Perbaikan tipe untuk max
  status += "\"remaining_time\":" + String(remaining) + ",";
  status += "\"game_over\":" + String(gameOver ? "true" : "false");
  status += "}";
  
  if (client.publish(status_topic, status.c_str())) {
    Serial.println("Published status: " + status);
  } else {
    Serial.println("Failed to publish status");
  }
}

void endGame() {
  gameOver = true;
  String message = "Game Over: ";
  if (CorrectCount == 0) {
    message += "0 soal benar.";
  } else if (CorrectCount == 1) {
    message += "1 soal benar!";
  } else if (CorrectCount == 2) {
    message += "2 soal benar!";
  } else {
    message += "Semua benar!";
  }
  Serial.println(message);
  publishStatus();
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Connecting to HiveMQ...");
    String clientId = "ESP32Client-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("connected");
      client.subscribe(start_topic);
      client.subscribe(answer_topic);
      client.setCallback(callback);
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" retry in 5s");
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(9600);
  Serial.println("=== ESP32 Starting ===");

  // Setup pins
  for (int i = 0; i < 2; i++) pinMode(LED_Chance[i], OUTPUT);
  for (int i = 0; i < 3; i++) pinMode(LED_Ans[i], OUTPUT);
  digitalWrite(LED_Chance[0], LOW);
  digitalWrite(LED_Chance[1], LOW);
  digitalWrite(LED_Ans[0], LOW);
  digitalWrite(LED_Ans[1], LOW);
  digitalWrite(LED_Ans[2], LOW);

  // WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
  Serial.println(WiFi.localIP());

  // MQTT
  client.setServer(mqtt_server, 1883);
  reconnect();
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  if (!gameStarted || gameOver) {
    delay(100);
    return;
  }

  bool isBlinking = (AnsCount < 3 && ChanceCount < 2);

  // Timeout
  if (isBlinking && (millis() - startTimer >= timerDuration)) {
    Serial.println("Waktu habis!");
    digitalWrite(LED_Chance[ChanceCount], HIGH);
    ChanceCount++;
    startTimer = millis();
    if (ChanceCount >= 2) {
      Serial.println("Game Over! Timeout.");
      endGame();
    } else {
      if (AnsCount < 2) {
        AnsCount++;
        Serial.print("Pertanyaan selanjutnya: ");
        Serial.println(Questions[AnsCount]);
      } else {
        Serial.print("Tetap di soal terakhir: ");
        Serial.println(Questions[AnsCount]);
      }
    }
    publishStatus();
  }

  if (isBlinking) {
    unsigned long currentMillis = millis();
    long elapsedTime = currentMillis - startTimer;
    long remainingTime = timerDuration - elapsedTime;
    long blinkInt = BlinkInterval(remainingTime);

    if (currentMillis - previousMillis >= blinkInt) {
      previousMillis = currentMillis;
      int ledState = digitalRead(LED_Chance[ChanceCount]);
      digitalWrite(LED_Chance[ChanceCount], !ledState ? HIGH : LOW);
    }

    static unsigned long lastPublish = 0;
    if (currentMillis - lastPublish > 500) {
      lastPublish = currentMillis;
      publishStatus();
    }
  }
}