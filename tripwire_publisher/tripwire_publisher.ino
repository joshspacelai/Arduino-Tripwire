#include <SPI.h>
#include <Ethernet.h>
#include <PubSubClient.h>

// --- Ethernet & MQTT Settings ---
// Assign a unique MAC address (check sticker on your Ethernet shield, or keep this default)
byte mac[] = { 0xBE, 0xEB, 0xBE, 0xEB, 0xBA, 0xAD };
IPAddress arduino_ip(192, 168, 50, 3);

// Replace with your Docker host computer's local IP address
// IPAddress mqtt_server(192, 168, 1, 100); 
IPAddress mqtt_server(192, 168, 50, 1); 
const int mqtt_port = 1883;
const char* mqtt_topic = "tripwire/status";

EthernetClient ethClient;
PubSubClient client(ethClient);

// --- Laser Tripwire Settings ---
const int ldrPin = A0;       // 3-pin analog photoresistor connected to A0
int baseline = 0;
int threshold = 0;
const int sensitivity = 100; // Change needed to trigger
bool beamBroken = false;     // State lock to prevent repeated triggers

void setup_ethernet() {
  Serial.println("Configuring static Ethernet IP...");

  // Start Ethernet with static IP (returns void, so no 'if == 0' check)
  Ethernet.begin(mac, arduino_ip);
  delay(1500); // Give the shield a moment to initialize

  // Check for hardware or unplugged cable
  if (Ethernet.hardwareStatus() == EthernetNoHardware) {
    Serial.println("Ethernet shield was not found.");
    while (true) {
      delay(1000); // Halt if shield is missing
    }
  } 
  if (Ethernet.linkStatus() == LinkOFF) {
    Serial.println("Ethernet cable is not connected.");
  }

  Serial.print("Ethernet connected! Arduino IP: ");
  Serial.println(Ethernet.localIP());
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Connecting to MQTT server...");
    String clientId = "ArduinoEthTripwire-" + String(random(0xffff), HEX);

    if (client.connect(clientId.c_str())) {
      Serial.println("connected!");
      client.publish(mqtt_topic, "ONLINE - Armed");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" retrying in 3 seconds...");
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(9600);
  
  setup_ethernet();
  client.setServer(mqtt_server, mqtt_port);

  // --- Auto-Calibrate Laser ---
  // Aim laser directly at the sensor to begin calibration
  Serial.println("Aim laser at sensor to begin");
  while (analogRead(ldrPin) > 100) {} //Wait until laser is aimed at sensor
  Serial.println("Calibrating... Keep laser aimed at sensor");
  long total = 0;
  for (int i = 0; i < 50; i++) {
    total += analogRead(ldrPin);
    delay(20);
  }
  baseline = total / 50;

  // KY-018 outputs LOWER values in bright light, HIGHER when blocked
  threshold = baseline + sensitivity;

  Serial.print("Baseline (Laser ON): ");
  Serial.println(baseline);
  Serial.print("Trigger Threshold: ");
  Serial.println(threshold);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();       // Keep MQTT connection alive
  Ethernet.maintain(); // Renew DHCP lease if needed

  int lightLevel = analogRead(ldrPin);

  // 1. Trigger ONCE when the beam is broken
  if (lightLevel > threshold && !beamBroken) {
    beamBroken = true;
    Serial.println("TRIPWIRE TRIGGERED!");
    String msg = "TRIGGERED";
    client.publish(mqtt_topic, msg.c_str());
  } 
  // 2. Re-arm only after light returns near baseline
  else if (lightLevel <= (baseline + 30) && beamBroken) {
    beamBroken = false;
    Serial.println("Beam restored - Ready.");
  }

  delay(20);
}
