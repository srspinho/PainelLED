// =====================================================================
// 05_RelogioNTP
// Relógio com hora da internet (NTP) no painel HUB75 64x32.
//
// Tela: dia da semana e data (âmbar), hora grande com ":" piscando
// (azul) e barra dos segundos (verde). Brilho reduz à noite.
// =====================================================================
#include <WiFi.h>
#include <time.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

// ======== CONFIGURE AQUI ========
const char *WIFI_SSID  = "NOME_DA_SUA_REDE";
const char *WIFI_SENHA = "SENHA_DA_SUA_REDE";

const char *FUSO = "<-03>3";          // Horário de Brasília (sem horário de verão)
const char *NTP1 = "a.st1.ntp.br";    // Servidor NTP oficial do Brasil
const char *NTP2 = "pool.ntp.org";

const uint8_t BRILHO_DIA   = 60;      // 0 a 255
const uint8_t BRILHO_NOITE = 10;
const int HORA_NOITE_INICIO = 22;     // das 22h...
const int HORA_NOITE_FIM    = 7;      // ...até as 7h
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

MatrixPanel_I2S_DMA *display = nullptr;
uint16_t PRETO, corHora, corData, corBarra, corTrilho, corAviso;

const char *DIAS[] = {"DOM", "SEG", "TER", "QUA", "QUI", "SEX", "SAB"};

// Mostra uma mensagem centralizada (usada na inicialização)
void mensagem(const char *txt, uint16_t cor) {
  display->clearScreen();
  display->setTextSize(1);
  display->setTextColor(cor);
  int16_t x1, y1;
  uint16_t w, h;
  display->getTextBounds(txt, 0, 0, &x1, &y1, &w, &h);
  display->setCursor((PANEL_W - w) / 2, (PANEL_H - h) / 2);
  display->print(txt);
}

void ajustaBrilho(int hora) {
  static int brilhoAtual = -1;
  bool noite = (hora >= HORA_NOITE_INICIO || hora < HORA_NOITE_FIM);
  int novo = noite ? BRILHO_NOITE : BRILHO_DIA;
  if (novo != brilhoAtual) {
    display->setBrightness8(novo);
    brilhoAtual = novo;
  }
}

void desenhaRelogio(const struct tm &t) {
  char data[16], hora[8];
  snprintf(data, sizeof(data), "%s %02d/%02d", DIAS[t.tm_wday], t.tm_mday, t.tm_mon + 1);
  snprintf(hora, sizeof(hora), "%02d:%02d", t.tm_hour, t.tm_min);
  if (t.tm_sec % 2) hora[2] = ' ';   // ":" pisca a cada segundo

  // Texto com cor de fundo: sobrescreve o anterior sem apagar a tela (sem piscar)
  display->setTextSize(1);
  display->setTextColor(corData, PRETO);
  display->setCursor(5, 1);
  display->print(data);

  display->setTextSize(2);
  display->setTextColor(corHora, PRETO);
  display->setCursor(3, 11);
  display->print(hora);

  // Barra dos segundos na parte de baixo
  int largura = (t.tm_sec + 1) * PANEL_W / 60;
  display->fillRect(0, 30, PANEL_W, 2, corTrilho);
  display->fillRect(0, 30, largura, 2, corBarra);
}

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

  PRETO     = display->color565(0, 0, 0);
  corHora   = display->color565(0, 170, 255);
  corData   = display->color565(255, 150, 0);
  corBarra  = display->color565(0, 255, 60);
  corTrilho = display->color565(0, 25, 8);
  corAviso  = display->color565(255, 255, 255);

  // Wi-Fi
  mensagem("WiFi...", corAviso);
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
  mensagem("NTP...", corAviso);
  configTzTime(FUSO, NTP1, NTP2);
  struct tm t;
  while (!getLocalTime(&t, 1000)) {
    Serial.println("Aguardando hora do NTP...");
  }
  Serial.println("Hora sincronizada!");
  display->clearScreen();
}

void loop() {
  static int ultimoSegundo = -1;
  struct tm t;

  if (getLocalTime(&t, 10) && t.tm_sec != ultimoSegundo) {
    ultimoSegundo = t.tm_sec;
    ajustaBrilho(t.tm_hour);
    desenhaRelogio(t);
  }
  delay(20);
}
