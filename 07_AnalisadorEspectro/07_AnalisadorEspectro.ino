// =====================================================================
// 07_AnalisadorEspectro
// Analisador de espectro de áudio ambiente no painel HUB75 64x32:
// 32 barras finas (1 pixel + 1 de espaço), de ~50 Hz a 16 kHz em
// escala logarítmica, com picos que caem devagar e ajuste automático
// de sensibilidade.
//
// Placa:      ESP32 WROOM ("ESP32 Dev Module"). Não serve para a S3
//             Super Mini, que não tem pinos livres para o microfone.
// Microfone:  INMP441 (I2S digital).
// Bibliotecas: ESP32-HUB75-MatrixPanel-DMA, Adafruit GFX,
//              arduinoFFT (Enrique Condes) versão 2.x.
//
// SEM MICROFONE? Deixe MODO_DEMO = true: o sketch gera um som sintético
// (uma varredura de frequência + uma batida grave) para testar o painel.
//
// Monitor Serial (115200): digite + ou - e Enter para mudar a
// sensibilidade.
// =====================================================================
#include <ESP_I2S.h>
#include <arduinoFFT.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#if defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Este sketch e para a ESP32 WROOM (ESP32 Dev Module)."
#endif

// ======== CONFIGURE AQUI ========
// true  = som sintético de demonstração (não precisa de microfone)
// false = usa o microfone INMP441
const bool MODO_DEMO = true;

// Microfone INMP441 (L/R no GND, VDD no 3V3)
const int MIC_SCK = 32;
const int MIC_WS  = 33;
const int MIC_SD  = 35;
// Se o microfone não responder, troque para I2S_STD_SLOT_RIGHT
const int MIC_CANAL = I2S_STD_SLOT_LEFT;

const uint8_t BRILHO = 40;              // 0 a 255

float TOPO_MINIMO_DB = -50.0f;          // sensibilidade: mais negativo = mais sensível
const float FAIXA_DB = 40.0f;           // diferença entre barra vazia e cheia
const float INCLINACAO_DB_OITAVA = 3.0f;// realça os agudos (espectro "plano" para música)
const float F_MIN = 50.0f;              // frequência da primeira barra (Hz)
const float F_MAX = 16000.0f;           // frequência da última barra (Hz)

const float QUEDA_BARRA = 0.8f;         // pixels por quadro que a barra desce
const float QUEDA_PICO  = 0.25f;        // pixels por quadro que o pico desce
const int   SEGURA_PICO = 20;           // quadros que o pico fica parado no alto

const bool DEBUG = false;               // mostra níveis no Monitor Serial
// ================================

// ----- Pinos do painel (ESP32 WROOM, padrão da biblioteca) -----
const int P_R1 = 25, P_G1 = 26, P_B1 = 27;
const int P_R2 = 14, P_G2 = 12, P_B2 = 13;
const int P_A  = 23, P_B  = 19, P_C  = 5,  P_D = 17;
const int P_CLK = 16, P_LAT = 4, P_OE = 15;

#define PANEL_W 64
#define PANEL_H 32
#define PANEL_CHAIN 1

#define TAXA_AMOSTRAS 32000   // Hz
#define N_FFT   1024          // tamanho da FFT (31,25 Hz por "bin")
#define N_NOVAS 512           // amostras novas por quadro (~62 quadros/s)
#define N_BARRAS 32

MatrixPanel_I2S_DMA *display = nullptr;
I2SClass i2s;

float janela[N_FFT];          // últimas N_FFT amostras (janela deslizante)
float vReal[N_FFT];
float vImag[N_FFT];
int32_t bruto[N_NOVAS];
float novas[N_NOVAS];

ArduinoFFT<float> FFT(vReal, vImag, N_FFT, TAXA_AMOSTRAS, true);

int   binIni[N_BARRAS], binFim[N_BARRAS];
float compensacao[N_BARRAS];
float altura[N_BARRAS];
float pico[N_BARRAS];
int   seguraPico[N_BARRAS];
float topoDb = -50.0f;

uint16_t corNivel[PANEL_H];
uint16_t BRANCO;

// ---------- Faixas de frequência ----------

void calculaBandas() {
  const float larguraBin = (float)TAXA_AMOSTRAS / N_FFT;
  int anterior = 2;   // ignora o DC e o primeiro bin (ruído muito grave)

  for (int i = 0; i < N_BARRAS; i++) {
    float f0 = F_MIN * powf(F_MAX / F_MIN, (float)i / N_BARRAS);
    float f1 = F_MIN * powf(F_MAX / F_MIN, (float)(i + 1) / N_BARRAS);
    int b0 = max(anterior, (int)lroundf(f0 / larguraBin));
    int b1 = max(b0 + 1, (int)lroundf(f1 / larguraBin));
    b1 = min(b1, N_FFT / 2);
    b0 = min(b0, b1 - 1);
    binIni[i] = b0;
    binFim[i] = b1;
    anterior = b1;

    float fCentro = (b0 + b1) * 0.5f * larguraBin;
    compensacao[i] = INCLINACAO_DB_OITAVA * log2f(fCentro / F_MIN);

    Serial.printf("Barra %2d: %5.0f a %5.0f Hz\n", i, b0 * larguraBin, b1 * larguraBin);
  }
}

// ---------- Cores (verde embaixo -> amarelo -> vermelho no topo) ----------

void calculaCores() {
  for (int k = 0; k < PANEL_H; k++) {
    float t = (float)k / (PANEL_H - 1);
    uint8_t r = (t < 0.5f) ? (uint8_t)(510 * t) : 255;
    uint8_t g = (t < 0.5f) ? 255 : (uint8_t)(255 * (1.0f - (t - 0.5f) * 2.0f));
    corNivel[k] = display->color565(r, g, 0);
  }
  BRANCO = display->color565(255, 255, 255);
}

// ---------- Fonte de áudio ----------

// Som sintético: varredura de 60 Hz a 12 kHz a cada 6 s + batida grave
void geraDemo(float *s) {
  static float faseVarre = 0, faseGrave = 0;
  static uint32_t n = 0;
  for (int k = 0; k < N_NOVAS; k++, n++) {
    float t = (float)n / TAXA_AMOSTRAS;

    float pos = fmodf(t, 6.0f) / 6.0f;
    float fVarre = 60.0f * powf(200.0f, pos);
    faseVarre += TWO_PI * fVarre / TAXA_AMOSTRAS;
    if (faseVarre > TWO_PI) faseVarre -= TWO_PI;

    float envelope = expf(-fmodf(t, 0.5f) * 12.0f);
    faseGrave += TWO_PI * 70.0f / TAXA_AMOSTRAS;
    if (faseGrave > TWO_PI) faseGrave -= TWO_PI;

    float ruido = random(-1000, 1001) * 0.000002f;
    s[k] = 0.05f * sinf(faseVarre) + 0.2f * envelope * sinf(faseGrave) + ruido;
  }

  // Mantém o ritmo de tempo real (N_NOVAS amostras = 16 ms)
  static uint32_t proximo = 0;
  uint32_t periodo = (uint32_t)N_NOVAS * 1000000UL / TAXA_AMOSTRAS;
  uint32_t agora = micros();
  if (proximo == 0 || (int32_t)(agora - proximo) > (int32_t)periodo) proximo = agora;
  while ((int32_t)(micros() - proximo) < 0) { }
  proximo += periodo;
}

bool leMicrofone(float *s) {
  size_t lidos = i2s.readBytes((char *)bruto, sizeof(bruto));
  if (lidos != sizeof(bruto)) return false;
  for (int k = 0; k < N_NOVAS; k++) {
    // O INMP441 envia 24 bits alinhados à esquerda em palavras de 32 bits
    s[k] = (float)(bruto[k] >> 8) / 8388608.0f;
  }
  return true;
}

// ---------- Processamento ----------

void processa() {
  // Desliza a janela e acrescenta as amostras novas
  memmove(janela, janela + N_NOVAS, (N_FFT - N_NOVAS) * sizeof(float));
  memcpy(janela + (N_FFT - N_NOVAS), novas, N_NOVAS * sizeof(float));

  // Remove o nível DC
  float media = 0;
  for (int k = 0; k < N_FFT; k++) media += janela[k];
  media /= N_FFT;
  for (int k = 0; k < N_FFT; k++) {
    vReal[k] = janela[k] - media;
    vImag[k] = 0;
  }

  FFT.windowing(FFTWindow::Hann, FFTDirection::Forward);
  FFT.compute(FFTDirection::Forward);
  FFT.complexToMagnitude();

  // Nível de cada barra em dB (1,0 = senoide em escala máxima)
  const float norm = 4.0f / N_FFT;
  float nivel[N_BARRAS];
  float maxDb = -200;
  for (int i = 0; i < N_BARRAS; i++) {
    float m = 0;
    for (int b = binIni[i]; b < binFim[i]; b++) m = max(m, vReal[b]);
    nivel[i] = 20.0f * log10f(m * norm + 1e-9f) + compensacao[i];
    maxDb = max(maxDb, nivel[i]);
  }

  // Ajuste automático de sensibilidade: o topo acompanha o som mais forte
  // e desce devagar (3 dB por segundo), sem passar do mínimo configurado
  topoDb = max(topoDb - 0.05f, maxDb);
  topoDb = max(topoDb, TOPO_MINIMO_DB);
  float baseDb = topoDb - FAIXA_DB;

  for (int i = 0; i < N_BARRAS; i++) {
    float alvo = (nivel[i] - baseDb) / FAIXA_DB * PANEL_H;
    alvo = constrain(alvo, 0.0f, (float)PANEL_H);

    if (alvo > altura[i]) altura[i] = alvo;                     // sobe na hora
    else altura[i] = max(alvo, altura[i] - QUEDA_BARRA);        // desce devagar

    if (altura[i] >= pico[i]) {
      pico[i] = altura[i];
      seguraPico[i] = SEGURA_PICO;
    } else if (seguraPico[i] > 0) {
      seguraPico[i]--;
    } else {
      pico[i] = max(altura[i], pico[i] - QUEDA_PICO);
    }
  }

  if (DEBUG) {
    static uint32_t tDebug = 0;
    static int quadros = 0;
    quadros++;
    if (millis() - tDebug > 2000) {
      Serial.printf("%.0f quadros/s | mais forte: %.1f dB | topo: %.1f dB\n",
                    quadros * 1000.0f / (millis() - tDebug), maxDb, topoDb);
      tDebug = millis();
      quadros = 0;
    }
  }
}

// ---------- Desenho ----------

void desenha() {
  display->clearScreen();
  for (int i = 0; i < N_BARRAS; i++) {
    int x = i * 2;
    int h = (int)(altura[i] + 0.5f);
    for (int k = 0; k < h; k++) {
      display->drawPixel(x, PANEL_H - 1 - k, corNivel[k]);
    }
    int p = (int)(pico[i] + 0.5f);
    if (p > 0) display->drawPixel(x, PANEL_H - p, BRANCO);
  }
  display->flipDMABuffer();
}

// ---------- Setup e loop ----------

void setup() {
  Serial.begin(115200);
  delay(500);

  // Painel com buffer duplo (desenha num quadro enquanto mostra o outro)
  // Ordem: R1, G1, B1, R2, G2, B2, A, B, C, D, E, LAT, OE, CLK
  HUB75_I2S_CFG::i2s_pins pinos = {
    P_R1, P_G1, P_B1, P_R2, P_G2, P_B2,
    P_A, P_B, P_C, P_D, -1,
    P_LAT, P_OE, P_CLK
  };
  HUB75_I2S_CFG cfg(PANEL_W, PANEL_H, PANEL_CHAIN, pinos);
  cfg.double_buff = true;

  display = new MatrixPanel_I2S_DMA(cfg);
  if (!display->begin()) {
    Serial.println("Falha ao iniciar o painel");
    while (true) delay(1000);
  }
  display->setBrightness8(BRILHO);
  display->clearScreen();
  display->flipDMABuffer();
  display->clearScreen();

  calculaCores();
  calculaBandas();

  if (MODO_DEMO) {
    Serial.println("MODO DEMO: som sintetico (sem microfone)");
  } else {
    // O painel usa o I2S1; o microfone fica com o I2S0
    i2s.setPins(MIC_SCK, MIC_WS, -1, MIC_SD);
    if (!i2s.begin(I2S_MODE_STD, TAXA_AMOSTRAS, I2S_DATA_BIT_WIDTH_32BIT,
                   I2S_SLOT_MODE_MONO, MIC_CANAL)) {
      Serial.println("Falha ao iniciar o microfone I2S");
      while (true) delay(1000);
    }
    Serial.println("Microfone INMP441 iniciado");
  }
  Serial.println("Digite + ou - para ajustar a sensibilidade");
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == '+') TOPO_MINIMO_DB -= 3;   // mais sensível
    if (c == '-') TOPO_MINIMO_DB += 3;   // menos sensível
    if (c == '+' || c == '-') Serial.printf("Sensibilidade (topo minimo): %.0f dB\n", TOPO_MINIMO_DB);
  }

  if (MODO_DEMO) {
    geraDemo(novas);
  } else if (!leMicrofone(novas)) {
    return;
  }

  processa();
  desenha();
}
