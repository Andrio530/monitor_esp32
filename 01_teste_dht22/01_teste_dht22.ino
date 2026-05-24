#include <Arduino.h>
#include <DHT.h>

// Pino DATA do DHT22 ligado ao GPIO 4 do ESP32
#define PIN_DHT 26

// Tipo do sensor utilizado
#define TIPO_DHT DHT22

DHT dht(PIN_DHT, TIPO_DHT);

void setup() {
  Serial.begin(115200);

  dht.begin();

  Serial.println("Teste do sensor DHT22 / AM2302");
  Serial.println("Aguardando primeira leitura...");
}

void loop() {
  // O DHT22 não deve ser lido muito rapidamente.
  delay(2500);

  float umidade = dht.readHumidity();
  float temperatura = dht.readTemperature();

  if (isnan(umidade) || isnan(temperatura)) {
    Serial.println("ERRO: falha na leitura do DHT22.");
    return;
  }

  Serial.print("Temperatura: ");
  Serial.print(temperatura, 1);
  Serial.print(" °C | Umidade: ");
  Serial.print(umidade, 1);
  Serial.println(" %");
}