#include <SPI.h>
#include <Ethernet.h>
#include <PubSubClient.h>
#include <LiquidCrystal.h>

LiquidCrystal lcd(7, 8, 2, 3, 5, 6);

// --- Ethernet & MQTT Settings (must match the tripwire's network) ---
byte mac[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED };  // different from the tripwire's MAC
IPAddress arduino_ip(192, 168, 50, 5);
IPAddress mqtt_server(192, 168, 50, 1);
const int mqtt_port = 1883;
const char* mqtt_topic = "tripwire/status";
const char* device_topic = "tripwire/device";

EthernetClient ethClient;
PubSubClient client(ethClient);

int triggerCount = 0;

void showLine(int row, const char* text) {
  Serial.println(text);
//  lcd.setCursor(0, row);
//  lcd.print(text);
//  for (int i = strlen(text); i < 16; i++) lcd.print(' ');  // clear leftovers
}

void showCount() {
  char line[17];
  snprintf(line, sizeof(line), "Count: %d", triggerCount);
  showLine(1, line);
}

// Runs every time a message arrives on a subscribed topic
void callback(char* topic, byte* payload, unsigned int length) {
  char msg[17];
  unsigned int n = (length < 16) ? length : 16; //Cap at 16 for LCD display limit
  memcpy(msg, payload, n);
  msg[n] = '\0';            // MQTT payloads aren't null-terminated

  Serial.print("Received [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(msg);

  showLine(0, msg);         // show on top row: latest status

  if (strcmp(msg, "TRIGGERED") == 0) {
    triggerCount++;
    showCount();
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Connecting to MQTT broker...");
    showLine(0, "Connecting MQTT");
    String clientId = "ArduinoSubscriber-" + String(random(0xffff), HEX);
    Serial.println("client ID: " + clientId);
    String  connectMsg = clientId + " - Connected";

    if (client.connect(clientId.c_str())) {
      Serial.println("connected!");
      client.subscribe(mqtt_topic);
      client.publish(device_topic, connectMsg.c_str());
      showLine(0, "Waiting...");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" retrying in 3 seconds...");
      showLine(0, "MQTT failed");
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  showLine(0, "Starting...");

  Ethernet.begin(mac, arduino_ip);   // static IP, no DHCP (no router)
  delay(1500);

  if (Ethernet.hardwareStatus() == EthernetNoHardware) {
    showLine(0, "No Ethernet");
    while (true) delay(1000);
  }
  if (Ethernet.linkStatus() == LinkOFF) {
    Serial.println("Ethernet cable is not connected.");
  }
  Serial.print("Receiver IP: ");
  Serial.println(Ethernet.localIP());

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
  showLine(0, "Ready");
  showCount();
  randomSeed(analogRead(5));
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();   // checks for incoming messages and calls callback()
  Ethernet.maintain();
}
