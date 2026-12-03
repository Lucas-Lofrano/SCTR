# SCTR – Módulo 1 (MU trifásica)

Projeto da disciplina Sistemas Computacionais em Tempo Real (UFU). Inicie o Claude Code sempre
nesta pasta (raiz do repositório): é daqui que ele lê `.claude/settings.json`.

## Estrutura

- `latex/`: TR-01 — fonte LaTeX (`main.tex`, `secoes/`, `scripts/`) e PDF compilado (`main.pdf`)
- `docs/`: `CONTEXTO_PROJETO.md`, `interface_serial.md` (contrato da USB), `plano_agentes_serial.md`,
  `mudancas_tr01_serial.md`
- `docs/referencias/`: `WeActStudio_ESP32-C6-MINI/` (esquemático, contorno, STEP), manual do FNIRSI 2C53P, `Metodologia.pdf`,
  exemplo de requisitos (`ex_mod1/`)
- `datasheets/`: PDFs dos componentes (fonte citável de todo limite usado)
- `hardware/`: PCB em KiCad — regras em `hardware/CLAUDE.md`
- `firmware/`: ESP-IDF + FreeRTOS — regras em `firmware/CLAUDE.md`

**Antes de trabalhar em `hardware/` ou `firmware/`, leia o CLAUDE.md daquela pasta.**

## Contexto do projeto

- Merging Unit de corrente trifásica sobre a WeAct ESP32-C6-Mini (sem cristal de 32 kHz), usando o ADC
  interno do ESP32-C6.
- Sensor SCT-013-000, fundo de escala aceito de 10 A RMS. A placa aceita o SCT e também a entrada de um
  gerador de funções (bancada: FNIRSI 2C53P, osciloscópio de 2 canais + multímetro + gerador).
- Alimentação: só pela USB-C da WeAct (a entrada externa via Mini560 foi retirada em 26/11/2026).
- Comunicação: MU → USB (serial CDC) → notebook-ponte → UDP/TCP num switch de 6 portas sem roteador nem DHCP
  (IPv4 estático), onde estão os demais módulos (autorizado pelo professor em 03/12/2026; contrato em
  `docs/interface_serial.md`).
- Exatidão do RMS não é o foco (tolerância de até 10 %); o objetivo é integrar as ferramentas.
  O Módulo 1 responde apenas pela sua parcela do orçamento de 32 ms; o restante é dos Módulos 2/6.

## Fontes e prioridade

1. **TR-01** (`latex/main.pdf`; fonte em `latex/`): requisitos com ID e critérios de aceitação. Prevalece.
   Se o PDF parecer desatualizado em relação ao `main.tex`/`secoes/`, avisar antes de usar.
2. **docs/CONTEXTO_PROJETO.md** (Seção 6.3 para hardware).
3. **docs/referencias/WeActStudio_ESP32-C6-MINI/ESP32_C6_MINI_Sch.pdf**: esquemático da WeAct ESP32-C6-Mini.
4. **Datasheets** (`datasheets/`). Todo valor que dependa de datasheet cita arquivo e página/tabela.
   Sem acesso à fonte: dizer isso e pedir o dado. Nunca usar valor "típico" de memória como limite.

## Regras gerais

- **Não suponha nada.** Dimensões mecânicas, footprints, pinagem de módulo, capacidade da CNC,
  disponibilidade de peças e detalhes do ambiente são perguntados ao usuário.
- Conflito entre TR-01 e contexto, ou requisito que a solução não atende: **parar** e apresentar o
  problema com opções.
- Mostrar a conta de todo cálculo.
- Ao fim de cada etapa, parar e aguardar aprovação. Fazer commit no git antes de começar cada etapa.
- Quando uma decisão mudar o TR-01 ou o CONTEXTO_PROJETO.md, apontar a mudança em vez de editar sozinho.
