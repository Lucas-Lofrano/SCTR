# Roteamento (etapa 2 do layout)

Ferramentas para rotear a placa em face única (só B.Cu, sem vias) com o Freerouting 2.5.0
(`freerouting-2.5.0.jar`, github.com/freerouting/freerouting, SHA-256
f6f51bb02245e8e717f9359bd260cc9c5c0b1bc0acc8b7cb2cd5b8ffeb5de3c7; não fica no repositório).

Regras da CNC (usuário, 27/11/2026): trilha mínima 0,5 mm e isolação mínima 0,4 mm. Plano de GND em B.Cu
com 0,5 mm de isolação.

| Arquivo | Função |
|---|---|
| `faixa.py` | Trilhas pré-roteadas da faixa embaixo de R4–R6 (3V3A, GEN_BUF_IN, GND) |
| `exporta_dsn.py` | Regras na cópia, DSN, keepout ao lado da antena e corredor de GND; tira o GND (vira plano) |
| `freerouting.sh` | Roda o Freerouting sem interface, sem telemetria e com configuração isolada |
| `importa_ses.py` | Importa o resultado (.ses) na placa |
| `plano_gnd.py` | Área sem cobre ao lado da antena e zona de GND em B.Cu, preenchida (`GND_SOLIDO=1`: pads ligados sem alívio térmico, como na placa) |
| `ilhas_gnd.py` | Lista os pedaços do plano de GND e os pads de cada um |
| `ciclo.sh` | Ciclo completo numa cópia: posiciona → pré-rota → DSN → Freerouting → importa → GND → DRC |

Tudo roda em cópias; a placa do repositório só recebe o resultado.

Refazer a placa: `FREEROUTING_JAR=... GND_SOLIDO=1 ./ciclo.sh /tmp/trabalho final` e copiar
`/tmp/trabalho/hardware/modulo1/final.kicad_pcb` para `hardware/modulo1/sctr_mod1.kicad_pcb` (KiCad fechado);
depois `exporta_dsn.regras()` no `.kicad_pro` do repositório. O Freerouting é determinístico com a mesma entrada.
