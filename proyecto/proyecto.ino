#include <WiFi.h>
#include <PubSubClient.h>

// 1. CREDENCIALES WI-FI Y BROKER MQTT
const char* ssid = "nombre de wifi";
const char* password = "contraseña";
const char* mqtt_server = "broker.hivemq.com"; // Broker público gratuito para pruebas
const int mqtt_port = 1883;

// Tópicos MQTT
const char* topic_pub = "tolva/telemetria";
const char* topic_sub = "tolva/comandos";

// Pines UART2 conectados a la Black Pill
#define RXD2 16 // Conectar a PA9 (TX) de la Black Pill
#define TXD2 17 // Conectar a PA10 (RX) de la Black Pill

WiFiClient espClient;
PubSubClient client(espClient);

// Función que se dispara automáticamente cuando llega un mensaje desde MQTT
void callback(char* topic, byte* payload, unsigned int length) {
  String comando = "";
  for (unsigned int i = 0; i < length; i++) {
    comando += (char)payload[i];
  }
  comando.trim();

  Serial.println("Comando MQTT recibido: " + comando);

  // Reenvía el comando exacto hacia la Black Pill por UART2
  if (comando == "MOTOR=1*" || comando == "MOTOR=0.5*" || comando == "MOTOR=0*") {
    Serial2.print(comando);
  }
}

void setup_wifi() {
  delay(10);
  Serial.print("Conectando a Wi-Fi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi conectado. IP: " + WiFi.localIP().toString());
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Conectando al broker MQTT...");
    // Crea un ID único para evitar desconexiones en brokers públicos
    String clientId = "ESP32-Tolva-" + String(random(0xffff), HEX);
    
    if (client.connect(clientId.c_str())) {
      Serial.println("Conectado!");
      client.subscribe(topic_sub); // Se suscribe para escuchar órdenes
    } else {
      Serial.print("Fallo, rc=");
      Serial.print(client.state());
      Serial.println(" reintentando en 3 segundos...");
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2); // Misma velocidad que USART1 en STM32

  setup_wifi();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop(); // Mantiene viva la escucha de comandos MQTT

  // Leer trama JSON enviada por la Black Pill cada segundo
  if (Serial2.available()) {
    String jsonStr = Serial2.readStringUntil('\n');
    jsonStr.trim();

    // Verifica que sea un JSON válido antes de publicarlo
    if (jsonStr.startsWith("{") && jsonStr.endsWith("}")) {
      Serial.println("Publicando en MQTT: " + jsonStr);
      client.publish(topic_pub, jsonStr.c_str());
    }
  }
}
