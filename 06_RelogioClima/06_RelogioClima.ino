// =====================================================================
// 06_RelogioClima
// Relógio NTP + previsão do tempo (Open-Meteo, gratuito, sem chave)
// no painel HUB75 64x32.
//
// Alterna entre três telas:
//   Relógio (15 s) -> Agora (7 s) -> Amanhã (7 s)
//
// Bibliotecas: ESP32-HUB75-MatrixPanel-DMA, Adafruit GFX, ArduinoJson 7.x
// =====================================================================
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

// ======== CONFIGURE AQUI ========
const char *WIFI_SSID  = "NOME_DA_SUA_REDE";
const char *WIFI_SENHA = "SENHA_DA_SUA_REDE";

// Coordenadas da sua cidade (exemplo: São Paulo)
const float LATITUDE  = -23.5505;
const float LONGITUDE = -46.6333;

const char *FUSO = "<-03>3";          // Horário de Brasília
const char *NTP1 = "a.st1.ntp.br";
const char *NTP2 = "pool.ntp.org";

const uint8_t BRILHO_DIA   = 60;
const uint8_t BRILHO_NOITE = 10;
const int HORA_NOITE_INICIO = 22;
const int HORA_NOITE_FIM    = 7;

const unsigned long INTERVALO_CLIMA = 15UL * 60 * 1000;   // atualiza a cada 15 min
const unsigned long DURACAO[] = {15000, 7000, 7000};       // relógio, agora, amanhã (ms)
// ================================

// ----- Pinos -----
#if defined(CONFIG_IDF_TARGET_ESP32S3)
// ESP32-S3 Super Mini
const int P_R1 = 1,  P_G1 = 2,  P_B1 = 3;
const int P_R2 = 4,  P_G2 = 5,  P_B2 = 6;
const int P_A  = 7,  P_B  = 8,  P_C  = 9,  P_D = 10;
const int P_CLK = 11, P_LAT = 12, P_OE = 13;
#else
// ESP32 WROOM (pinos padrão da biblioteca)
const int P_R1 = 25, P_G1 = 26, P_B1 = 27;
const int P_R2 = 14, P_G2 = 12, P_B2 = 13;
const int P_A  = 23, P_B  = 19, P_C  = 5,  P_D = 17;
const int P_CLK = 16, P_LAT = 4, P_OE = 15;
#endif

#define PANEL_W 64
#define PANEL_H 32
#define PANEL_CHAIN 1

enum { TELA_RELOGIO = 0, TELA_AGORA = 1, TELA_AMANHA = 2 };

MatrixPanel_I2S_DMA *display = nullptr;

uint16_t PRETO, BRANCO, CINZA, CINZA_ESCURO, AMARELO, LARANJA, VERMELHO,
         AZUL, AZUL_CLARO, LUA, corHora, corData, corBarra, corTrilho;

const char *DIAS[] = {"DOM", "SEG", "TER", "QUA", "QUI", "SEX", "SAB"};

struct Clima {
  bool valido = false;
  float tempAtual = 0;
  int umidade = 0;
  int codigoAtual = 0;
  bool dia = true;
  float minHoje = 0, maxHoje = 0;
  float minAmanha = 0, maxAmanha = 0;
  int codigoAmanha = 0;
  int chuvaAmanha = 0;
} clima;

int tela = TELA_RELOGIO;
unsigned long tTela = 0;
unsigned long tClima = 0;
int ultimoSegundo = -1;

// ---------- Utilitários de desenho ----------

void textoCentralizado(const char *txt, int y, uint16_t cor) {
  display->setTextSize(1);
  display->setTextColor(cor);
  int16_t x1, y1;
  uint16_t w, h;
  display->getTextBounds(txt, 0, 0, &x1, &y1, &w, &h);
  display->setCursor((PANEL_W - w) / 2, y);
  display->print(txt);
}

void mensagem(const char *txt) {
  display->clearScreen();
  textoCentralizado(txt, 12, BRANCO);
}

void grau(int x, int y, int r, uint16_t cor) {
  display->drawCircle(x, y, r, cor);
}

void gota(int x, int y, uint16_t cor) {
  display->drawPixel(x + 1, y + 2, cor);
  display->fillCircle(x + 1, y + 4, 1, cor);
}

uint16_t corTemp(float t) {
  if (t < 15) return AZUL_CLARO;
  if (t < 25) return BRANCO;
  if (t < 30) return AMARELO;
  return VERMELHO;
}

void minMax(int x, int y, float mn, float mx) {
  display->setTextSize(1);
  display->setCursor(x, y);
  display->setTextColor(AZUL_CLARO);
  display->print((int)lroundf(mn));
  display->setTextColor(CINZA);
  display->print('/');
  display->setTextColor(LARANJA);
  display->print((int)lroundf(mx));
}

// ---------- Ícones (área de 16x16 a partir de x, y) ----------

void sol(int cx, int cy, int r, uint16_t c) {
  display->fillCircle(cx, cy, r, c);
  int a = r + 2, b = r + 3;
  display->drawLine(cx, cy - b, cx, cy - a, c);
  display->drawLine(cx, cy + a, cx, cy + b, c);
  display->drawLine(cx - b, cy, cx - a, cy, c);
  display->drawLine(cx + a, cy, cx + b, cy, c);
  int d = (r + 2) * 7 / 10 + 1;
  display->drawPixel(cx - d, cy - d, c);
  display->drawPixel(cx + d, cy - d, c);
  display->drawPixel(cx - d, cy + d, c);
  display->drawPixel(cx + d, cy + d, c);
}

void lua(int cx, int cy, int r) {
  display->fillCircle(cx, cy, r, LUA);
  display->fillCircle(cx + r / 2 + 1, cy - r / 2, r - 1, PRETO);
}

void nuvem(int x, int y, uint16_t c) {
  display->fillCircle(x + 5, y + 9, 3, c);
  display->fillCircle(x + 9, y + 7, 4, c);
  display->fillCircle(x + 12, y + 10, 3, c);
  display->fillRect(x + 3, y + 10, 11, 3, c);
}

void desenhaIcone(int codigo, bool dia, int x, int y) {
  if (codigo == 0) {                                   // céu limpo
    if (dia) sol(x + 8, y + 8, 4, AMARELO);
    else     lua(x + 8, y + 8, 5);
  } else if (codigo <= 2) {                            // parcialmente nublado
    if (dia) sol(x + 5, y + 5, 2, AMARELO);
    else     lua(x + 5, y + 5, 3);
    nuvem(x, y + 2, BRANCO);
  } else if (codigo == 3) {                            // nublado
    nuvem(x, y + 1, CINZA);
  } else if (codigo == 45 || codigo == 48) {           // neblina
    for (int i = 0; i < 4; i++)
      display->drawFastHLine(x + (i % 2) * 2, y + 4 + i * 3, 13, CINZA);
  } else if (codigo >= 51 && codigo <= 57) {           // garoa
    nuvem(x, y - 2, CINZA);
    for (int i = 0; i < 3; i++) {
      display->drawPixel(x + 4 + i * 4, y + 13, AZUL_CLARO);
      display->drawPixel(x + 3 + i * 4, y + 15, AZUL_CLARO);
    }
  } else if ((codigo >= 61 && codigo <= 67) || (codigo >= 80 && codigo <= 82)) {  // chuva
    nuvem(x, y - 2, CINZA);
    for (int i = 0; i < 3; i++)
      display->drawLine(x + 5 + i * 4, y + 12, x + 4 + i * 4, y + 15, AZUL);
  } else if ((codigo >= 71 && codigo <= 77) || codigo == 85 || codigo == 86) {   // neve
    nuvem(x, y - 2, CINZA);
    for (int i = 0; i < 3; i++) {
      display->drawPixel(x + 4 + i * 4, y + 13, BRANCO);
      display->drawPixel(x + 6 + i * 4, y + 15, BRANCO);
    }
  } else if (codigo >= 95) {                           // tempestade
    nuvem(x, y - 2, CINZA_ESCURO);
    display->drawLine(x + 9, y + 10, x + 7, y + 12, AMARELO);
    display->drawLine(x + 7, y + 12, x + 9, y + 12, AMARELO);
    display->drawLine(x + 9, y + 12, x + 7, y + 15, AMARELO);
  } else {
    nuvem(x, y + 1, CINZA);
  }
}

const char *descricao(int codigo) {
  if (codigo == 0) return "Ceu limpo";
  if (codigo <= 2) return "Parc.nubl.";
  if (codigo == 3) return "Nublado";
  if (codigo == 45 || codigo == 48) return "Neblina";
  if (codigo >= 51 && codigo <= 57) return "Garoa";
  if (codigo >= 61 && codigo <= 67) return "Chuva";
  if (codigo >= 80 && codigo <= 82) return "Pancadas";
  if ((codigo >= 71 && codigo <= 77) || codigo == 85 || codigo == 86) return "Neve";
  if (codigo >= 95) return "Tempestade";
  return "---";
}

// ---------- Telas ----------

void desenhaRelogio(const struct tm &t) {
  char data[16], hora[8];
  snprintf(data, sizeof(data), "%s %02d/%02d", DIAS[t.tm_wday], t.tm_mday, t.tm_mon + 1);
  snprintf(hora, sizeof(hora), "%02d:%02d", t.tm_hour, t.tm_min);
  if (t.tm_sec % 2) hora[2] = ' ';

  display->setTextSize(1);
  display->setTextColor(corData, PRETO);
  display->setCursor(5, 1);
  display->print(data);

  display->setTextSize(2);
  display->setTextColor(corHora, PRETO);
  display->setCursor(3, 11);
  display->print(hora);

  int largura = (t.tm_sec + 1) * PANEL_W / 60;
  display->fillRect(0, 30, PANEL_W, 2, corTrilho);
  display->fillRect(0, 30, largura, 2, corBarra);
}

void desenhaTelaAgora() {
  display->clearScreen();
  desenhaIcone(clima.codigoAtual, clima.dia, 0, 0);

  // Temperatura atual (grande)
  uint16_t cor = corTemp(clima.tempAtual);
  display->setTextSize(2);
  display->setTextColor(cor);
  display->setCursor(20, 1);
  display->print((int)lroundf(clima.tempAtual));
  grau(display->getCursorX() + 1, 3, 2, cor);

  // Descrição
  textoCentralizado(descricao(clima.codigoAtual), 17, BRANCO);

  // Mínima / máxima de hoje
  minMax(0, 25, clima.minHoje, clima.maxHoje);

  // Umidade (alinhada à direita)
  char buf[8];
  snprintf(buf, sizeof(buf), "%d%%", clima.umidade);
  int x = PANEL_W - (int)strlen(buf) * 6 + 1;
  gota(x - 4, 25, AZUL_CLARO);
  display->setTextColor(AZUL_CLARO);
  display->setCursor(x, 25);
  display->print(buf);
}

void desenhaTelaAmanha() {
  display->clearScreen();
  textoCentralizado("AMANHA", 0, corData);
  desenhaIcone(clima.codigoAmanha, true, 2, 10);

  minMax(24, 12, clima.minAmanha, clima.maxAmanha);

  gota(24, 21, AZUL_CLARO);
  display->setTextColor(AZUL_CLARO);
  display->setCursor(29, 21);
  display->printf("%d%%", clima.chuvaAmanha);
}

void desenhaTela() {
  if (tela == TELA_AGORA) desenhaTelaAgora();
  else if (tela == TELA_AMANHA) desenhaTelaAmanha();
}

// ---------- Clima (Open-Meteo) ----------

bool atualizaClima() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Clima: sem Wi-Fi");
    return false;
  }

  // HTTP simples (sem TLS): evita o erro -11 (timeout) do HTTPS no ESP32
  char url[400];
  snprintf(url, sizeof(url),
           "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,relative_humidity_2m,weather_code,is_day"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
           "&timezone=auto&forecast_days=2",
           LATITUDE, LONGITUDE);

  String corpo;
  bool ok = false;

  // Até 3 tentativas
  for (int tentativa = 1; tentativa <= 3 && !ok; tentativa++) {
    WiFiClient cliente;
    HTTPClient http;
    http.setTimeout(15000);
    http.useHTTP10(true);   // resposta simples, sem "chunked"

    Serial.printf("Clima: tentativa %d (memoria livre: %u bytes)\n",
                  tentativa, ESP.getFreeHeap());

    if (!http.begin(cliente, url)) {
      Serial.println("Falha ao iniciar HTTP");
      continue;
    }
    int codigo = http.GET();
    if (codigo == HTTP_CODE_OK) {
      corpo = http.getString();
      ok = true;
    } else {
      Serial.printf("Erro HTTP: %d (%s)\n", codigo, http.errorToString(codigo).c_str());
      delay(1000);
    }
    http.end();
  }
  if (!ok) return false;

  JsonDocument doc;
  DeserializationError erro = deserializeJson(doc, corpo);
  if (erro) {
    Serial.printf("Erro JSON: %s\n", erro.c_str());
    Serial.println(corpo);   // mostra o que o servidor respondeu
    return false;
  }

  JsonObject atual = doc["current"];
  JsonObject diario = doc["daily"];

  clima.tempAtual    = atual["temperature_2m"] | 0.0f;
  clima.umidade      = atual["relative_humidity_2m"] | 0;
  clima.codigoAtual  = atual["weather_code"] | 0;
  clima.dia          = (atual["is_day"] | 1) == 1;
  clima.minHoje      = diario["temperature_2m_min"][0] | 0.0f;
  clima.maxHoje      = diario["temperature_2m_max"][0] | 0.0f;
  clima.minAmanha    = diario["temperature_2m_min"][1] | 0.0f;
  clima.maxAmanha    = diario["temperature_2m_max"][1] | 0.0f;
  clima.codigoAmanha = diario["weather_code"][1] | 0;
  clima.chuvaAmanha  = diario["precipitation_probability_max"][1] | 0;
  clima.valido = true;

  Serial.printf("Clima: %.1f C, umidade %d%%, codigo %d (%s)\n",
                clima.tempAtual, clima.umidade, clima.codigoAtual,
                descricao(clima.codigoAtual));
  Serial.printf("Amanha: %.0f/%.0f C, chuva %d%%, codigo %d\n",
                clima.minAmanha, clima.maxAmanha, clima.chuvaAmanha, clima.codigoAmanha);
  return true;
}

// ---------- Brilho ----------

void ajustaBrilho(int hora) {
  static int brilhoAtual = -1;
  bool noite = (hora >= HORA_NOITE_INICIO || hora < HORA_NOITE_FIM);
  int novo = noite ? BRILHO_NOITE : BRILHO_DIA;
  if (novo != brilhoAtual) {
    display->setBrightness8(novo);
    brilhoAtual = novo;
  }
}

// ---------- Setup e loop ----------

void setup() {
  Serial.begin(115200);

  // Ordem: R1, G1, B1, R2, G2, B2, A, B, C, D, E, LAT, OE, CLK
  HUB75_I2S_CFG::i2s_pins pinos = {
    P_R1, P_G1, P_B1, P_R2, P_G2, P_B2,
    P_A, P_B, P_C, P_D, -1,
    P_LAT, P_OE, P_CLK
  };
  HUB75_I2S_CFG cfg(PANEL_W, PANEL_H, PANEL_CHAIN, pinos);

  display = new MatrixPanel_I2S_DMA(cfg);
  if (!display->begin()) {
    Serial.println("Falha ao iniciar o painel");
    while (true) delay(1000);
  }
  display->setBrightness8(BRILHO_DIA);
  display->setTextWrap(false);

  PRETO        = display->color565(0, 0, 0);
  BRANCO       = display->color565(255, 255, 255);
  CINZA        = display->color565(150, 150, 150);
  CINZA_ESCURO = display->color565(80, 80, 80);
  AMARELO      = display->color565(255, 200, 0);
  LARANJA      = display->color565(255, 110, 0);
  VERMELHO     = display->color565(255, 40, 0);
  AZUL         = display->color565(0, 90, 255);
  AZUL_CLARO   = display->color565(80, 180, 255);
  LUA          = display->color565(255, 240, 150);
  corHora      = display->color565(0, 170, 255);
  corData      = display->color565(255, 150, 0);
  corBarra     = display->color565(0, 255, 60);
  corTrilho    = display->color565(0, 25, 8);

  // Wi-Fi
  mensagem("WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
  Serial.print("Conectando ao Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.printf("\nConectado! IP: %s\n", WiFi.localIP().toString().c_str());

  // NTP
  mensagem("NTP...");
  configTzTime(FUSO, NTP1, NTP2);
  struct tm t;
  while (!getLocalTime(&t, 1000)) {
    Serial.println("Aguardando hora do NTP...");
  }
  Serial.println("Hora sincronizada!");

  // Primeira leitura do clima
  mensagem("Clima...");
  atualizaClima();
  tClima = millis();

  display->clearScreen();
  tTela = millis();
}

void loop() {
  // Atualiza o clima periodicamente (se falhar, tenta de novo em 1 minuto)
  if (millis() - tClima > INTERVALO_CLIMA) {
    if (atualizaClima()) {
      tClima = millis();
      if (tela != TELA_RELOGIO) desenhaTela();
    } else {
      tClima = millis() - INTERVALO_CLIMA + 60000;
    }
  }

  // Troca de tela
  if (millis() - tTela > DURACAO[tela]) {
    int proxima = clima.valido ? (tela + 1) % 3 : TELA_RELOGIO;
    tTela = millis();
    if (proxima != tela) {
      tela = proxima;
      display->clearScreen();
      ultimoSegundo = -1;
      if (tela != TELA_RELOGIO) desenhaTela();
    }
  }

  // Relógio
  struct tm t;
  if (getLocalTime(&t, 10)) {
    ajustaBrilho(t.tm_hour);
    if (tela == TELA_RELOGIO && t.tm_sec != ultimoSegundo) {
      ultimoSegundo = t.tm_sec;
      desenhaRelogio(t);
    }
  }
  delay(20);
}
