#include <Arduino.h>
#include <DHT.h>
#include <TM1637Display.h>
#include <stdlib.h>
#include <math.h>

// DHT22 / AM2302
constexpr uint8_t PIN_DHT = 26;
#define TIPO_DHT DHT22

// Display HW-069 / TM1637
constexpr uint8_t PIN_DISPLAY_CLK = 5;
constexpr uint8_t PIN_DISPLAY_DIO = 18;

// LED interno da placa ESP32
constexpr uint8_t PIN_LED_ALERTA = 2;
constexpr bool LED_ATIVO_EM_HIGH = true;

// Preparado para inclusao futura de buzzer ativo
constexpr bool BUZZER_INSTALADO = false;
constexpr uint8_t PIN_BUZZER = 19;
constexpr bool BUZZER_ATIVO_EM_HIGH = true;

// O DHT22 deve ser lido em intervalos superiores a aproximadamente 2 s.
constexpr unsigned long INTERVALO_SENSOR_MS = 2500;

// Envio automatico dos dados pelo monitor serial.
constexpr unsigned long INTERVALO_TELEMETRIA_MS = 2500;

// Tempo de permanencia de cada informacao no display.
constexpr unsigned long INTERVALO_TELA_MS = 2000;

// Limites padrao para acionamento do alerta.
constexpr float TEMP_MAX_PADRAO = 30.0f;
constexpr float UMID_MAX_PADRAO = 75.0f;

// Objetos dos perifericos.
DHT dht(PIN_DHT, TIPO_DHT);
TM1637Display display(PIN_DISPLAY_CLK, PIN_DISPLAY_DIO);

// Mutex para proteger os dados compartilhados entre tasks.
SemaphoreHandle_t mutexDados = nullptr;

// Estrutura dos dados do sistema
struct DadosSistema {
  float temperatura = NAN;
  float umidade = NAN;

  float tempMax = TEMP_MAX_PADRAO;
  float umidMax = UMID_MAX_PADRAO;

  bool primeiraLeituraRealizada = false;
  bool leituraValida = false;
  bool falhaSensor = false;

  bool modoTesteAlerta = false;
  bool alertaAtivo = false;

  unsigned long totalLeiturasValidas = 0;
};

DadosSistema dados;

constexpr uint8_t SIMBOLO_H = 0x76;        // H
constexpr uint8_t SIMBOLO_C = 0x39;        // C
constexpr uint8_t SIMBOLO_GRAU = 0x63;     // Aproximacao visual do simbolo °
constexpr uint8_t SIMBOLO_E = 0x79;        // E
constexpr uint8_t SIMBOLO_R = 0x50;        // r
constexpr uint8_t SIMBOLO_TRACO = 0x40;    // -
constexpr uint8_t SIMBOLO_VAZIO = 0x00;

// Funcoes
void escreverSaidaDigital(uint8_t pino, bool ativo, bool ativoEmHigh) {
  digitalWrite(pino, (ativo == ativoEmHigh) ? HIGH : LOW);
}

void atualizarEstadoAlertaBloqueado() {
  if (!dados.leituraValida) {
    dados.alertaAtivo = false;
    return;
  }

  bool excedeuLimite =
      dados.temperatura > dados.tempMax ||
      dados.umidade > dados.umidMax;

  dados.alertaAtivo = dados.modoTesteAlerta || excedeuLimite;
}

DadosSistema copiarDados() {
  DadosSistema copia;

  if (xSemaphoreTake(mutexDados, pdMS_TO_TICKS(50)) == pdTRUE) {
    copia = dados;
    xSemaphoreGive(mutexDados);
  }

  return copia;
}

//Funcoes display
void exibirAguardando() {
  uint8_t tela[] = {
    SIMBOLO_TRACO,
    SIMBOLO_TRACO,
    SIMBOLO_TRACO,
    SIMBOLO_TRACO
  };

  display.setSegments(tela);
}

void exibirErroSensor() {
  uint8_t tela[] = {
    SIMBOLO_E,
    SIMBOLO_R,
    SIMBOLO_R,
    SIMBOLO_VAZIO
  };

  display.setSegments(tela);
}

void exibirTemperatura(float temperatura) {

  int valor = static_cast<int>(roundf(temperatura));

  if (valor > 99 || valor < -40) {
    exibirErroSensor();
    return;
  }

  uint8_t tela[4] = {
    SIMBOLO_VAZIO,
    SIMBOLO_VAZIO,
    SIMBOLO_GRAU,
    SIMBOLO_C
  };

  if (valor >= 10) {
    tela[0] = display.encodeDigit((valor / 10) % 10);
    tela[1] = display.encodeDigit(valor % 10);
  } 
  else if (valor >= 0) {
    tela[1] = display.encodeDigit(valor);
  } 
  else if (valor >= -9) {
    tela[0] = SIMBOLO_TRACO;
    tela[1] = display.encodeDigit(abs(valor));
  } 
  else {

    int absoluto = abs(valor);

    tela[0] = SIMBOLO_TRACO;
    tela[1] = display.encodeDigit((absoluto / 10) % 10);
    tela[2] = display.encodeDigit(absoluto % 10);
    tela[3] = SIMBOLO_C;
  }

  display.setSegments(tela);
}

void exibirUmidade(float umidade) {
  /*
    Formato da umidade:

    H 59 -> 59% de umidade
    H100 -> 100% de umidade
  */

  int valor = constrain(static_cast<int>(roundf(umidade)), 0, 100);

  uint8_t tela[4] = {
    SIMBOLO_H,
    display.encodeDigit((valor / 100) % 10),
    display.encodeDigit((valor / 10) % 10),
    display.encodeDigit(valor % 10)
  };

  if (valor < 100) {
    tela[1] = SIMBOLO_VAZIO;
  }

  display.setSegments(tela);
}

// Funcoes UART
void enviarStatus(const DadosSistema &estado) {
  if (!estado.primeiraLeituraRealizada) {
    Serial.print("STATUS;LEITURA:AGUARDANDO");
  } 
  else if (!estado.leituraValida) {
    Serial.print("STATUS;LEITURA:ERRO");
  } 
  else {
    Serial.print("STATUS;TEMP:");
    Serial.print(estado.temperatura, 1);
    Serial.print(";UMID:");
    Serial.print(estado.umidade, 1);
  }

  Serial.print(";TMAX:");
  Serial.print(estado.tempMax, 1);

  Serial.print(";UMAX:");
  Serial.print(estado.umidMax, 1);

  Serial.print(";ALERTA:");
  Serial.print(estado.alertaAtivo ? "1" : "0");

  Serial.print(";TESTE:");
  Serial.print(estado.modoTesteAlerta ? "ON" : "OFF");

  Serial.print(";LED:INTERNO_GPIO2");

  Serial.print(";BUZZER:");
  Serial.print(BUZZER_INSTALADO ? "HABILITADO" : "NAO_INSTALADO");

  Serial.print(";LEITURAS:");
  Serial.println(estado.totalLeiturasValidas);
}

void enviarAjuda() {
  Serial.println();
  Serial.println("COMANDOS DISPONIVEIS:");
  Serial.println("STATUS                 -> consulta dados atuais");
  Serial.println("HELP                   -> mostra esta ajuda");
  Serial.println("SET_TEMP_MAX=30.0      -> altera limite maximo de temperatura");
  Serial.println("SET_UMID_MAX=75.0      -> altera limite maximo de umidade");
  Serial.println("TESTE_ALERTA=ON        -> forca LED interno aceso");
  Serial.println("TESTE_ALERTA=OFF       -> encerra teste de alerta");
  Serial.println("RESET_LIMITES          -> restaura TMAX=30.0 e UMAX=75.0");
  Serial.println();
}

bool obterNumeroDoComando(
  const String &comando,
  const String &prefixo,
  float &resultado
) {
  if (!comando.startsWith(prefixo)) {
    return false;
  }

  String texto = comando.substring(prefixo.length());
  texto.trim();

  if (texto.length() == 0) {
    return false;
  }

  char *fim = nullptr;
  float valor = strtof(texto.c_str(), &fim);

  if (fim == texto.c_str() || *fim != '\0' || isnan(valor)) {
    return false;
  }

  resultado = valor;
  return true;
}

void processarComando(String comando) {
  comando.trim();
  comando.toUpperCase();

  if (comando.length() == 0) {
    return;
  }

  if (comando == "STATUS") {
    enviarStatus(copiarDados());
    return;
  }

  if (comando == "HELP") {
    enviarAjuda();
    return;
  }

  if (comando == "TESTE_ALERTA=ON") {
    if (xSemaphoreTake(mutexDados, pdMS_TO_TICKS(50)) == pdTRUE) {
      dados.modoTesteAlerta = true;
      atualizarEstadoAlertaBloqueado();
      xSemaphoreGive(mutexDados);
    }

    Serial.println("OK;TESTE_ALERTA:ON");
    return;
  }

  if (comando == "TESTE_ALERTA=OFF") {
    if (xSemaphoreTake(mutexDados, pdMS_TO_TICKS(50)) == pdTRUE) {
      dados.modoTesteAlerta = false;
      atualizarEstadoAlertaBloqueado();
      xSemaphoreGive(mutexDados);
    }

    Serial.println("OK;TESTE_ALERTA:OFF");
    return;
  }

  if (comando == "RESET_LIMITES") {
    if (xSemaphoreTake(mutexDados, pdMS_TO_TICKS(50)) == pdTRUE) {
      dados.tempMax = TEMP_MAX_PADRAO;
      dados.umidMax = UMID_MAX_PADRAO;
      atualizarEstadoAlertaBloqueado();
      xSemaphoreGive(mutexDados);
    }

    Serial.println("OK;LIMITES:PADRAO");
    return;
  }

  float novoValor = 0.0f;

  if (obterNumeroDoComando(comando, "SET_TEMP_MAX=", novoValor)) {
    if (novoValor < -40.0f || novoValor > 80.0f) {
      Serial.println("ERRO;TMAX deve estar entre -40.0 e 80.0");
      return;
    }

    if (xSemaphoreTake(mutexDados, pdMS_TO_TICKS(50)) == pdTRUE) {
      dados.tempMax = novoValor;
      atualizarEstadoAlertaBloqueado();
      xSemaphoreGive(mutexDados);
    }

    Serial.print("OK;TMAX:");
    Serial.println(novoValor, 1);
    return;
  }

  if (obterNumeroDoComando(comando, "SET_UMID_MAX=", novoValor)) {
    if (novoValor < 0.0f || novoValor > 100.0f) {
      Serial.println("ERRO;UMAX deve estar entre 0.0 e 100.0");
      return;
    }

    if (xSemaphoreTake(mutexDados, pdMS_TO_TICKS(50)) == pdTRUE) {
      dados.umidMax = novoValor;
      atualizarEstadoAlertaBloqueado();
      xSemaphoreGive(mutexDados);
    }

    Serial.print("OK;UMAX:");
    Serial.println(novoValor, 1);
    return;
  }

  Serial.println("ERRO;COMANDO_DESCONHECIDO;ENVIE:HELP");
}

// Task 1 - Leitura do sensor DHT22
void tarefaSensor(void *parametro) {
  (void)parametro;

  /*
    O DHT22 precisa de alguns instantes apos a energizacao
    antes da primeira leitura.
  */
  vTaskDelay(pdMS_TO_TICKS(2000));

  TickType_t ultimoCiclo = xTaskGetTickCount();

  for (;;) {
    float umidade = dht.readHumidity();
    float temperatura = dht.readTemperature();

    bool leituraOk =
        !isnan(umidade) &&
        !isnan(temperatura);

    if (xSemaphoreTake(mutexDados, pdMS_TO_TICKS(100)) == pdTRUE) {
      dados.primeiraLeituraRealizada = true;
      dados.leituraValida = leituraOk;
      dados.falhaSensor = !leituraOk;

      if (leituraOk) {
        dados.temperatura = temperatura;
        dados.umidade = umidade;
        dados.totalLeiturasValidas++;
      }

      atualizarEstadoAlertaBloqueado();

      xSemaphoreGive(mutexDados);
    }

    vTaskDelayUntil(
      &ultimoCiclo,
      pdMS_TO_TICKS(INTERVALO_SENSOR_MS)
    );
  }
}

// Task 2 - Atualizacao do display
void tarefaDisplay(void *parametro) {
  (void)parametro;

  bool mostrarTemperatura = true;

  for (;;) {
    DadosSistema estado = copiarDados();

    if (!estado.primeiraLeituraRealizada) {
      exibirAguardando();
    } 
    else if (!estado.leituraValida) {
      exibirErroSensor();
    } 
    else if (mostrarTemperatura) {
      exibirTemperatura(estado.temperatura);
    } 
    else {
      exibirUmidade(estado.umidade);
    }

    mostrarTemperatura = !mostrarTemperatura;

    vTaskDelay(pdMS_TO_TICKS(INTERVALO_TELA_MS));
  }
}

// Task 3 - Led de Alerta
void tarefaAlerta(void *parametro) {
  (void)parametro;

  bool estadoPisca = false;

  for (;;) {
    DadosSistema estado = copiarDados();

    if (estado.falhaSensor) {
      /*
        Se houver erro no DHT22, o LED pisca.
        Assim e possivel diferenciar erro de sensor
        de alerta real de temperatura ou umidade.
      */
      estadoPisca = !estadoPisca;

      escreverSaidaDigital(
        PIN_LED_ALERTA,
        estadoPisca,
        LED_ATIVO_EM_HIGH
      );
    } 
    else {
      /*
        No funcionamento normal:
        - LED apagado: ambiente dentro dos limites
        - LED aceso: limite ultrapassado ou teste manual ativo
      */
      estadoPisca = false;

      escreverSaidaDigital(
        PIN_LED_ALERTA,
        estado.alertaAtivo,
        LED_ATIVO_EM_HIGH
      );
    }

    /*
      Codigo ja preparado para buzzer.
      Como BUZZER_INSTALADO esta false, ele nao sera acionado agora.
    */
    if (BUZZER_INSTALADO) {
      escreverSaidaDigital(
        PIN_BUZZER,
        estado.alertaAtivo,
        BUZZER_ATIVO_EM_HIGH
      );
    }

    vTaskDelay(
      pdMS_TO_TICKS(estado.falhaSensor ? 500 : 100)
    );
  }
}

// Tas 4 - Comunicacao UART
void tarefaUART(void *parametro) {
  (void)parametro;

  String comandoRecebido;
  comandoRecebido.reserve(64);

  unsigned long ultimoEnvio = 0;

  for (;;) {
    while (Serial.available() > 0) {
      char caractere = static_cast<char>(Serial.read());

      if (caractere == '\n' || caractere == '\r') {
        if (comandoRecebido.length() > 0) {
          processarComando(comandoRecebido);
          comandoRecebido = "";
        }
      } 
      else if (comandoRecebido.length() < 63) {
        comandoRecebido += caractere;
      }
    }

    unsigned long agora = millis();

    if (agora - ultimoEnvio >= INTERVALO_TELEMETRIA_MS) {
      enviarStatus(copiarDados());
      ultimoEnvio = agora;
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  // Configura LED interno como saida e inicia apagado.
  pinMode(PIN_LED_ALERTA, OUTPUT);
  escreverSaidaDigital(
    PIN_LED_ALERTA,
    false,
    LED_ATIVO_EM_HIGH
  );

  // Configuracao futura do buzzer.
  if (BUZZER_INSTALADO) {
    pinMode(PIN_BUZZER, OUTPUT);
    escreverSaidaDigital(
      PIN_BUZZER,
      false,
      BUZZER_ATIVO_EM_HIGH
    );
  }

  // Inicializa display.
  display.setBrightness(4, true);
  exibirAguardando();

  // Inicializa sensor DHT22.
  dht.begin();

  // Cria mutex para acesso seguro aos dados globais.
  mutexDados = xSemaphoreCreateMutex();

  if (mutexDados == nullptr) {
    Serial.println("ERRO FATAL: nao foi possivel criar o mutex.");

    while (true) {
      escreverSaidaDigital(
        PIN_LED_ALERTA,
        true,
        LED_ATIVO_EM_HIGH
      );
      delay(100);

      escreverSaidaDigital(
        PIN_LED_ALERTA,
        false,
        LED_ATIVO_EM_HIGH
      );
      delay(100);
    }
  }

  Serial.println();
  Serial.println("MONITOR ESP32 INICIADO");
  Serial.println("DHT22: GPIO 26");
  Serial.println("DISPLAY TM1637: CLK GPIO 5 / DIO GPIO 18");
  Serial.println("LED DE ALERTA: LED INTERNO GPIO 2");
  Serial.println("BUZZER: NAO INSTALADO");
  Serial.println("Envie HELP para listar comandos.");
  Serial.println();

  // Criacao das tarefas FreeRTOS.
  xTaskCreatePinnedToCore(
    tarefaSensor,
    "Sensor_DHT22",
    3072,
    nullptr,
    2,
    nullptr,
    1
  );

  xTaskCreatePinnedToCore(
    tarefaDisplay,
    "Display_TM1637",
    3072,
    nullptr,
    1,
    nullptr,
    1
  );

  xTaskCreatePinnedToCore(
    tarefaAlerta,
    "Alerta_LED",
    2048,
    nullptr,
    1,
    nullptr,
    1
  );

  xTaskCreatePinnedToCore(
    tarefaUART,
    "Comunicacao_UART",
    4096,
    nullptr,
    1,
    nullptr,
    1
  );
}

void loop() {
  /*
    O loop principal nao executa a logica da aplicacao.
    Todo o funcionamento ocorre nas tasks do FreeRTOS.
  */
  vTaskDelay(pdMS_TO_TICKS(1000));
}