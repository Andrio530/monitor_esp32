# Monitor Ambiental com ESP32-WROOM, DHT22, HW-069 e LED interno

## Componentes atualmente utilizados

- 1 ESP32-WROOM / ESP32 Dev Module
- 1 DHT22 / AM2302 de 3 pinos
- 1 display HW-069 / TM1637 com pinos VCC, GND, CLK e DIO
- Protoboard e jumpers
- Cabo USB de dados
- LED interno da placa no GPIO 2, já validado pelo teste do usuário

O firmware ficou preparado para um buzzer ativo futuro no GPIO 19, mas ele está desativado por configuração (`BUZZER_INSTALADO = false`).

## Ligações

| Componente | Pino | ESP32 |
|---|---|---|
| DHT22 | VCC / + | 3V3 |
| DHT22 | DATA / OUT / S | GPIO 26 |
| DHT22 | GND / - | GND |
| HW-069 | VCC | 3V3 |
| HW-069 | GND | GND |
| HW-069 | CLK | GPIO 5 |
| HW-069 | DIO | GPIO 18 |
| LED interno | Integrado | GPIO 2 |

## Bibliotecas Arduino IDE

Instalar pelo Library Manager:

1. `DHT sensor library` — Adafruit
2. `Adafruit Unified Sensor` — Adafruit
3. `TM1637Display` — Avishay Orpaz

## Configuração de upload

- Board: `ESP32 Dev Module`
- Baud do monitor serial: `115200`
- Final de linha do monitor serial: `Newline` ou `Both NL & CR`

## Funcionamento do display

- Temperatura: exibição com uma casa decimal, por exemplo `25.4`
- Umidade: exibição inteira identificada por `H`, por exemplo `H 59`
- Aguardando primeira leitura: `----`
- Falha de leitura: `Err`

## Funcionamento do LED interno

- Apagado: medições normais e dentro dos limites
- Aceso continuamente: alerta de temperatura/umidade ou teste forçado
- Piscando: falha na leitura do DHT22

## Comandos UART

```text
STATUS
HELP
SET_TEMP_MAX=28.0
SET_UMID_MAX=70.0
TESTE_ALERTA=ON
TESTE_ALERTA=OFF
RESET_LIMITES
```

## Tasks FreeRTOS

| Task | Função |
|---|---|
| `Sensor_DHT22` | Leitura do sensor a cada 2,5 s |
| `Display_TM1637` | Alternância entre temperatura e umidade |
| `Alerta_LED` | Controle do LED interno |
| `Comunicacao_UART` | Telemetria e recepção de comandos |

## Demonstração recomendada

1. Ligar a placa e mostrar `----` no display até a primeira leitura.
2. Mostrar temperatura e umidade alternando no display.
3. Abrir Monitor Serial e demonstrar as mensagens `STATUS`.
4. Enviar `TESTE_ALERTA=ON` para acender o LED interno.
5. Enviar `TESTE_ALERTA=OFF` para retornar ao funcionamento normal.
6. Enviar `SET_TEMP_MAX=20.0` para demonstrar o alerta baseado em requisito.
7. Enviar `RESET_LIMITES` para restaurar os limites padrão.
