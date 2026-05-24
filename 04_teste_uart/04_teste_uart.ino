#include <Arduino.h>

String buffer;

void setup() {
  Serial.begin(115200);
  Serial.println("UART pronta. Envie STATUS com quebra de linha.");
}

void loop() {
  while (Serial.available() > 0) {
    char recebido = (char)Serial.read();

    if (recebido == '\n') {
      buffer.trim();
      buffer.toUpperCase();

      if (buffer == "STATUS") {
        Serial.println("OK;UART:FUNCIONANDO");
      } else if (buffer.length() > 0) {
        Serial.println("ERRO;COMANDO_INVALIDO");
      }

      buffer = "";
    } else if (recebido != '\r' && buffer.length() < 64) {
      buffer += recebido;
    }
  }
}
