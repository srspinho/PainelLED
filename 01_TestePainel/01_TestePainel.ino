// =====================================================================
// 01_TestePainel
// Teste básico do painel P3-6432-2121-16S-D1.0 (HUB75, 64x32, 1/16)
// usando a biblioteca ESP32-HUB75-MatrixPanel-DMA.
//
// Sequência: cores sólidas -> linhas -> degradê -> texto rolando.
// Os pinos são escolhidos automaticamente pela placa selecionada na IDE
// (ESP32 WROOM ou ESP32-S3). Veja o README para a ligação.
// =====================================================================
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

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

uint16_t VERMELHO, VERDE, AZUL, BRANCO, PRETO, AMARELO;

void setup() {
  Serial.begin(115200);

  // Ordem: R1, G1, B1, R2, G2, B2, A, B, C, D, E, LAT, OE, CLK
  HUB75_I2S_CFG::i2s_pins pinos = {
    P_R1, P_G1, P_B1, P_R2, P_G2, P_B2,
    P_A, P_B, P_C, P_D, -1,
    P_LAT, P_OE, P_CLK
  };
  HUB75_I2S_CFG cfg(PANEL_W, PANEL_H, PANEL_CHAIN, pinos);

  // Ajustes opcionais, caso o painel mostre imagem errada:
  // cfg.driver = HUB75_I2S_CFG::FM6126A;   // painel não acende
  // cfg.clkphase = false;                  // pixels tremendo/deslocados
  // cfg.i2sspeed = HUB75_I2S_CFG::HZ_8M;   // fios longos

  display = new MatrixPanel_I2S_DMA(cfg);
  if (!display->begin()) {
    Serial.println("Falha ao iniciar o painel (memoria?)");
    while (true) delay(1000);
  }

  display->setBrightness8(60);   // 0-255; comece baixo para poupar a fonte
  display->clearScreen();

  VERMELHO = display->color565(255, 0, 0);
  VERDE    = display->color565(0, 255, 0);
  AZUL     = display->color565(0, 0, 255);
  BRANCO   = display->color565(255, 255, 255);
  PRETO    = display->color565(0, 0, 0);
  AMARELO  = display->color565(255, 200, 0);

  Serial.println("Painel iniciado");
}

// Teste 1: cores sólidas (verifica se R, G e B estão nos pinos certos)
void testeCores() {
  uint16_t cores[] = {VERMELHO, VERDE, AZUL, BRANCO};
  const char *nomes[] = {"Vermelho", "Verde", "Azul", "Branco"};
  for (int i = 0; i < 4; i++) {
    Serial.println(nomes[i]);
    display->fillScreen(cores[i]);
    delay(1000);
  }
}

// Teste 2: uma linha percorrendo o painel (verifica os endereços A, B, C, D)
void testeLinhas() {
  for (int y = 0; y < PANEL_H; y++) {
    display->fillScreen(PRETO);
    display->drawFastHLine(0, y, PANEL_W, VERDE);
    delay(40);
  }
  for (int x = 0; x < PANEL_W; x++) {
    display->fillScreen(PRETO);
    display->drawFastVLine(x, 0, PANEL_H, AZUL);
    delay(20);
  }
}

// Teste 3: degradê (verifica a profundidade de cor)
void testeDegrade() {
  for (int x = 0; x < PANEL_W; x++) {
    uint8_t v = x * 4;
    display->drawFastVLine(x, 0, 10, display->color565(v, 0, 0));
    display->drawFastVLine(x, 11, 10, display->color565(0, v, 0));
    display->drawFastVLine(x, 22, 10, display->color565(0, 0, v));
  }
  delay(2000);
}

// Teste 4: texto rolando
void testeTexto() {
  const char *msg = "Ola ESP32! Painel P3 64x32";
  int larguraTexto = strlen(msg) * 6;
  display->setTextWrap(false);
  display->setTextSize(1);
  for (int x = PANEL_W; x > -larguraTexto; x--) {
    display->fillScreen(PRETO);
    display->drawRect(0, 0, PANEL_W, PANEL_H, AZUL);
    display->setTextColor(AMARELO);
    display->setCursor(x, 12);
    display->print(msg);
    delay(30);
  }
}

void loop() {
  testeCores();
  testeLinhas();
  testeDegrade();
  testeTexto();
}
