// =====================================================================
// 03_TesteVisualBitBang
// Teste visual completo do painel HUB75 64x32 (1/16), sem biblioteca.
// Mostra uma tela diferente a cada 4 segundos: cores sólidas, linha
// descendo, borda e xadrez. Útil para separar problemas de hardware
// (ligação, alimentação) de problemas de configuração da biblioteca.
//
// Brilho: digite + ou - no Monitor Serial (115200) e aperte Enter.
// =====================================================================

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

const int W = 64;
const int H = 32;
const int ROWS = 16;   // 1/16: 16 endereços, metade de cima e de baixo juntas

int BRILHO_US = 15;    // tempo aceso por linha, em microssegundos

const char *nomes[] = {
  "Tudo VERMELHO", "Tudo VERDE", "Tudo AZUL", "Tudo BRANCO",
  "Linha verde descendo", "Borda branca", "Xadrez vermelho/azul"
};
const int NUM_MODOS = 7;

int modo = 0;
int linha = 0;
unsigned long tModo = 0, tLinha = 0;

void setRow(int r) {
  digitalWrite(P_A, r & 1);
  digitalWrite(P_B, (r >> 1) & 1);
  digitalWrite(P_C, (r >> 2) & 1);
  digitalWrite(P_D, (r >> 3) & 1);
}

// Cor do pixel: bit0 = R, bit1 = G, bit2 = B
uint8_t pixel(int x, int y) {
  switch (modo) {
    case 0: return 0b001;
    case 1: return 0b010;
    case 2: return 0b100;
    case 3: return 0b111;
    case 4: return (y == linha) ? 0b010 : 0;
    case 5: return (x == 0 || x == W - 1 || y == 0 || y == H - 1) ? 0b111 : 0;
    case 6: return (((x / 8) + (y / 8)) & 1) ? 0b001 : 0b100;
  }
  return 0;
}

void desenhaFrame() {
  for (int r = 0; r < ROWS; r++) {
    for (int x = 0; x < W; x++) {
      uint8_t cima  = pixel(x, r);
      uint8_t baixo = pixel(x, r + ROWS);
      digitalWrite(P_R1, cima & 1);
      digitalWrite(P_G1, (cima >> 1) & 1);
      digitalWrite(P_B1, (cima >> 2) & 1);
      digitalWrite(P_R2, baixo & 1);
      digitalWrite(P_G2, (baixo >> 1) & 1);
      digitalWrite(P_B2, (baixo >> 2) & 1);
      digitalWrite(P_CLK, HIGH);
      digitalWrite(P_CLK, LOW);
    }
    digitalWrite(P_OE, HIGH);    // apaga durante a troca de linha
    setRow(r);
    digitalWrite(P_LAT, HIGH);   // transfere os dados para a saída
    digitalWrite(P_LAT, LOW);
    digitalWrite(P_OE, LOW);     // acende a linha
    delayMicroseconds(BRILHO_US);
    digitalWrite(P_OE, HIGH);    // apaga antes de enviar a próxima
  }
}

void setup() {
  Serial.begin(115200);
  int pinos[] = {P_R1, P_G1, P_B1, P_R2, P_G2, P_B2,
                 P_A, P_B, P_C, P_D, P_CLK, P_LAT, P_OE};
  for (int p : pinos) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
  digitalWrite(P_OE, HIGH);
  delay(1000);
  Serial.printf("Modo %d: %s\n", modo, nomes[modo]);
  tModo = millis();
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == '+' && BRILHO_US < 200) BRILHO_US += 5;
    if (c == '-' && BRILHO_US > 1)   BRILHO_US = max(1, BRILHO_US - 5);
    if (c == '+' || c == '-') Serial.printf("Brilho: %d us\n", BRILHO_US);
  }

  if (millis() - tModo > 4000) {
    tModo = millis();
    modo = (modo + 1) % NUM_MODOS;
    linha = 0;
    Serial.printf("Modo %d: %s\n", modo, nomes[modo]);
  }
  if (modo == 4 && millis() - tLinha > 120) {
    tLinha = millis();
    linha = (linha + 1) % H;
  }
  desenhaFrame();
}
