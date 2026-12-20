// =====================================================================
// 02_TesteEnderecos
// Testa as linhas de endereço A, B, C e D do painel HUB75 64x32 (1/16),
// sem biblioteca (bit-bang).
//
// Acende uma linha de pontos vermelhos (1 a cada 4 colunas, brilho baixo)
// e troca o endereço a cada 2 segundos. O Monitor Serial (115200) informa
// quais linhas (contando de 0, de cima para baixo) deveriam acender.
//
// Diagnóstico rápido:
//  - Só acendem as linhas 7 e 15 (e 23 e 31): A, B e C não chegam ao painel.
//  - A linha nunca muda de 1 em 1 -> fio A; de 2 em 2 -> B;
//    de 4 em 4 -> C; de 8 em 8 -> D.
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

void setup() {
  Serial.begin(115200);
  int pinos[] = {P_R1, P_G1, P_B1, P_R2, P_G2, P_B2,
                 P_A, P_B, P_C, P_D, P_CLK, P_LAT, P_OE};
  for (int p : pinos) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
  digitalWrite(P_OE, HIGH);

  // Carrega uma linha: 1 pixel vermelho a cada 4, nas duas metades
  for (int x = 0; x < 64; x++) {
    bool aceso = (x % 4 == 0);
    digitalWrite(P_R1, aceso);
    digitalWrite(P_R2, aceso);
    digitalWrite(P_CLK, HIGH);
    digitalWrite(P_CLK, LOW);
  }
  digitalWrite(P_LAT, HIGH);
  digitalWrite(P_LAT, LOW);

  analogWrite(P_OE, 230);   // OE fica em LOW só ~10% do tempo: brilho baixo
  delay(1000);
  Serial.println("Teste de enderecos iniciado");
}

void loop() {
  for (int r = 0; r < 16; r++) {
    digitalWrite(P_A, r & 1);
    digitalWrite(P_B, (r >> 1) & 1);
    digitalWrite(P_C, (r >> 2) & 1);
    digitalWrite(P_D, (r >> 3) & 1);
    Serial.printf("Endereco %2d  (D C B A = %d %d %d %d)  -> devem acender as linhas %2d e %2d\n",
                  r, (r >> 3) & 1, (r >> 2) & 1, (r >> 1) & 1, r & 1, r, r + 16);
    delay(2000);
  }
}
