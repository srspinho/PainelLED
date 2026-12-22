# Painel LED HUB75 64x32 com ESP32

Sketches para Arduino IDE para controlar o painel **P3-6432-2121-16S-D1.0** com um ESP32: testes de diagnóstico, relógio NTP e relógio com previsão do tempo.

## Demonstração

[![Relógio com previsão do tempo no painel LED](media/demo.gif)](media/demo.mp4)

O `06_RelogioClima` rodando em uma ESP32 WROOM: relógio, tempo agora e previsão para amanhã. Clique na imagem para abrir o [vídeo completo (MP4)](media/demo.mp4).

## O painel

| Código | Significado |
|---|---|
| **P3** | 3 mm entre os LEDs (pitch) |
| **6432** | 64 × 32 pixels RGB (cerca de 192 × 96 mm) |
| **2121** | LEDs SMD RGB de 2,1 × 2,1 mm |
| **16S** | Varredura 1/16 (usa as linhas A, B, C e D; a linha E não é usada) |
| **D1.0** | Revisão da placa |

Chips de seleção de linha: **RUC7258** (decodificador 3 para 8, compatível com o padrão). Não precisa de configuração especial de driver.

### Conector HUB75

O conector de **entrada** é aquele de onde partem as setas brancas impressas na placa.

```
  coluna ímpar  coluna par
      1  R1      G1  2
      3  B1      GND 4
      5  R2      G2  6
      7  B2      E   8   (não ligar)
      9  A       B  10
     11  C       D  12
     13  CLK     LAT 14
     15  OE      GND 16
```

**Para confirmar a orientação do conector**, use o multímetro em continuidade, com tudo desligado: entre o GND do conector de força e o conector de entrada, só os pinos **4 e 16** devem apitar.

## Ligação: ESP32 WROOM (recomendado)

| Painel (pino) | Sinal | ESP32 WROOM |
|---|---|---|
| 1 | R1 | GPIO 25 |
| 2 | G1 | GPIO 26 |
| 3 | B1 | GPIO 27 |
| 4 | GND | GND |
| 5 | R2 | GPIO 14 |
| 6 | G2 | GPIO 12 |
| 7 | B2 | GPIO 13 |
| 8 | E | não ligar |
| 9 | A | GPIO 23 |
| 10 | B | GPIO 19 |
| 11 | C | GPIO 5 |
| 12 | D | GPIO 17 |
| 13 | CLK | GPIO 16 |
| 14 | LAT | GPIO 4 |
| 15 | OE | GPIO 15 |
| 16 | GND | GND |

São os pinos padrão da biblioteca ESP32-HUB75-MatrixPanel-DMA.

- Use um módulo **WROOM**. No **WROVER**, os GPIO 16 e 17 são usados pela PSRAM.
- O **GPIO 12** é um pino de boot. Se a placa não gravar com o painel ligado, desconecte o fio do G2 durante a gravação.

## Ligação alternativa: ESP32-S3 Super Mini

| Sinal | GPIO | Sinal | GPIO |
|---|---|---|---|
| R1 | 1 | A | 7 |
| G1 | 2 | B | 8 |
| B1 | 3 | C | 9 |
| R2 | 4 | D | 10 |
| G2 | 5 | CLK | 11 |
| B2 | 6 | LAT | 12 |
| | | OE | 13 |

> ⚠️ Nos testes, essa combinação **não funcionou**: só as linhas 7, 15, 23 e 31 acendiam, sinal de que A, B e C não chegavam ao painel. Com a ESP32 WROOM, o mesmo painel funcionou de primeira. A ligação fica registrada para quem quiser investigar.

Os sketches escolhem os pinos **automaticamente** conforme a placa selecionada na IDE (WROOM ou S3). Não precisa editar nada.

## Alimentação

- **Fonte de 5 V com pelo menos 3 A**, ligada ao conector de força do painel (VCC e GND).
- **Ligue o GND da fonte ao GND do ESP32.** Sem o terra comum, o painel mostra lixo.
- Nunca alimente o painel pelo ESP32.

## Bibliotecas

Instale pelo Gerenciador de Bibliotecas da Arduino IDE:

- **ESP32 HUB75 LED MATRIX PANEL DMA Display** (mrfaptastic)
- **Adafruit GFX Library**
- **ArduinoJson** (Benoit Blanchon), **versão 7.x**. Só é necessária para o `06_RelogioClima`.
- **arduinoFFT** (Enrique Condes), **versão 2.x**. Só é necessária para o `07_AnalisadorEspectro`.

## Configuração da IDE

**ESP32 WROOM**

- Placa: **ESP32 Dev Module**
- Se a gravação travar em "Connecting...", segure o botão **BOOT**.

**ESP32-S3 Super Mini**

- Placa: **ESP32S3 Dev Module** (sem "Octal")
- USB CDC On Boot: **Enabled**
- USB Mode: **Hardware CDC and JTAG**
- Flash Size: **4MB**
- PSRAM: **Disabled**
- Se aparecer "porta ocupada" ou "Acesso negado": desconecte a placa, segure **BOOT**, conecte o cabo, solte o botão, selecione a nova porta COM e grave. No final, aperte **RST**.

## Sketches

| Pasta | O que faz |
|---|---|
| [`01_TestePainel`](01_TestePainel) | Teste com a biblioteca: cores sólidas, linhas, degradê e texto rolando |
| [`02_TesteEnderecos`](02_TesteEnderecos) | Teste das linhas de endereço A, B, C e D (sem biblioteca) |
| [`03_TesteVisualBitBang`](03_TesteVisualBitBang) | Teste visual completo sem biblioteca, com ajuste de brilho pelo Monitor Serial |
| [`04_TestadorPinos`](04_TestadorPinos) | Liga um pino por vez para conferir a ligação com multímetro |
| [`05_RelogioNTP`](05_RelogioNTP) | Relógio com hora da internet (NTP) |
| [`06_RelogioClima`](06_RelogioClima) | Relógio NTP + previsão do tempo (Open-Meteo) |
| [`07_AnalisadorEspectro`](07_AnalisadorEspectro) | Analisador de espectro de áudio ambiente com 32 barras (microfone INMP441) |

### Relógio (05 e 06)

No bloco **CONFIGURE AQUI**, no início do sketch, preencha:

- `WIFI_SSID` e `WIFI_SENHA`. O ESP32 só funciona em **Wi-Fi de 2,4 GHz**.
- `FUSO`: `"<-03>3"` para Brasília, `"<-04>4"` para Manaus e Cuiabá, `"<-02>2"` para Fernando de Noronha.
- Brilho de dia e de noite, e o horário em que o brilho noturno começa e termina.

> 🔒 **Não envie a senha real do Wi-Fi para o GitHub.** Preencha só na cópia local.

### Previsão do tempo (06)

Usa a API gratuita da [Open-Meteo](https://open-meteo.com/), que não exige cadastro nem chave. Além do Wi-Fi, preencha `LATITUDE` e `LONGITUDE` da sua cidade. No Google Maps, clique com o botão direito no local e clique nas coordenadas para copiar.

O painel alterna entre três telas:

- **Relógio** (15 s): data, hora e barra dos segundos.
- **Agora** (7 s): ícone do tempo, temperatura, descrição, mínima/máxima do dia e umidade.
- **Amanhã** (7 s): ícone, mínima/máxima e chance de chuva.

A previsão é atualizada a cada 15 minutos. A consulta usa **HTTP**, não HTTPS, porque o HTTPS causava o erro `-11` (tempo esgotado na leitura da resposta) no ESP32.

### Analisador de espectro (07)

Mostra o som ambiente em **32 barras finas** (1 pixel + 1 de espaço), de ~50 Hz a 16 kHz em escala logarítmica. As cores vão do verde (embaixo) ao vermelho (topo), e cada barra tem um pico branco que cai devagar. A sensibilidade se ajusta sozinha.

**Funciona só na ESP32 WROOM.** A S3 Super Mini não tem pinos livres para o microfone.

**Microfone: INMP441** (digital, I2S). A biblioteca do painel usa o periférico I2S1 do ESP32, e o microfone fica com o I2S0.

| INMP441 | ESP32 WROOM |
|---|---|
| VDD | 3V3 |
| GND | GND |
| L/R | GND (canal esquerdo) |
| SCK | GPIO 32 |
| WS | GPIO 33 |
| SD | GPIO 35 |

**Sem microfone ainda?** Deixe `MODO_DEMO = true` (o padrão). O sketch gera um som sintético, uma varredura de frequência mais uma batida grave, para testar o painel. Quando o microfone chegar, mude para `MODO_DEMO = false`.

Ajustes, no bloco **CONFIGURE AQUI**:

- `TOPO_MINIMO_DB`: sensibilidade. Também dá para ajustar com `+` e `-` no Monitor Serial (115200).
- `INCLINACAO_DB_OITAVA`: realce dos agudos.
- `QUEDA_BARRA`, `QUEDA_PICO` e `SEGURA_PICO`: velocidade das barras e dos picos.
- `DEBUG = true`: mostra os quadros por segundo e os níveis no Monitor Serial.

Se as barras não se mexerem com o microfone ligado, troque `MIC_CANAL` para `I2S_STD_SLOT_RIGHT`, ou ligue o L/R do INMP441 no 3V3.

## Solução de problemas (lições aprendidas)

| Sintoma | Causa / solução |
|---|---|
| `'const int B1' redeclared as different kind of entity` | `B1` já existe no core do Arduino (`binary.h`). Use outro nome, como `P_B1`. |
| `Could not open COMxx, the port is busy` / `Acesso negado` | Feche o Monitor Serial e outros programas que usam a porta. No S3, grave em modo **BOOT**. |
| Só acendem as linhas 7, 15, 23 e 31 | Os sinais A, B e C não chegam ao painel. Rode o `02_TesteEnderecos` e o `04_TestadorPinos`. |
| Padrão aleatório no painel | Falta o GND comum, um fio está errado ou o cabo flat está espelhado na protoboard. |
| Cabo flat + protoboard | O cabo **espelha** a pinagem. Conte os fios a partir da listra vermelha (fio 1 = R1). |
| Painel não acende | Tente `cfg.driver = HUB75_I2S_CFG::FM6126A;` |
| Pixels tremendo ou deslocados | Tente `cfg.clkphase = false;` |
| Erro HTTP `-11` na previsão | Use `http://` em vez de `https://` (já corrigido no sketch 06). |
