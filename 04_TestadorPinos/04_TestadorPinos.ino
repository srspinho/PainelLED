// =====================================================================
// 04_TestadorPinos
// Liga um pino de cada vez por 3 segundos, para conferir a ligação com
// um multímetro. Meça entre o GND e o pino indicado no conector do
// painel: deve aparecer ~3,3 V só nele.
//
// IMPORTANTE: desligue a fonte de 5 V do painel durante este teste.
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

struct Pino { int gpio; const char *sinal; int hub75; };

Pino pinos[] = {
  {P_R1, "R1", 1},  {P_G1, "G1", 2},  {P_B1, "B1", 3},
  {P_R2, "R2", 5},  {P_G2, "G2", 6},  {P_B2, "B2", 7},
  {P_A,  "A",  9},  {P_B,  "B", 10},  {P_C,  "C", 11},  {P_D, "D", 12},
  {P_CLK, "CLK", 13}, {P_LAT, "LAT", 14}, {P_OE, "OE", 15}
};
const int N = sizeof(pinos) / sizeof(pinos[0]);

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < N; i++) {
    pinMode(pinos[i].gpio, OUTPUT);
    digitalWrite(pinos[i].gpio, LOW);
  }
  delay(1500);
}

void loop() {
  for (int i = 0; i < N; i++) {
    Serial.printf(">> %-3s  GPIO %2d  ->  pino %2d do HUB75: deve ter 3,3 V\n",
                  pinos[i].sinal, pinos[i].gpio, pinos[i].hub75);
    digitalWrite(pinos[i].gpio, HIGH);
    delay(3000);
    digitalWrite(pinos[i].gpio, LOW);
  }
  Serial.println("---- reiniciando o ciclo ----");
}
