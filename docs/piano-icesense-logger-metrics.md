# Piano IceSense: logger IMU e metriche deterministiche

Piano di sviluppo IceSense su Portenta H7: prima un logger IMU su flash QSPI per le sessioni in pista, poi elaborazione algoritmica (non ML) dei dati raccolti, prima offline in Python e poi on-device.

Obiettivo immediato: registrare l’IMU durante il pattinaggio, poi estrarre metriche fisiche **senza TinyML**. L’AI (Toe-Pick vs Edge) resta lavoro futuro, come nel PoC [Edge_AI_On_Ice-Ponsetti-Vurchio-Tindiglia.pdf](Edge_AI_On_Ice-Ponsetti-Vurchio-Tindiglia.pdf).

## Vincoli scelti

- MCU: Arduino Portenta H7 (ABX00042), firmware sul core M7
- IMU: **LSM6DSV16X** (I2C in bring-up; SPI se servono FIFO + microfono in seguito)
- Storage: **QSPI 16 MB** con LittleFS (niente SD)
- Campionamento: **100 Hz**, 6 assi, come da requisiti di sistema

La Portenta **non ha IMU a bordo**: LSM6DSV16X va cablato a 3.3 V / GND / I2C (SDA/SCL). L’orientamento degli assi sul pattino va documentato (foto + convenzione XYZ): senza quello le metriche di tilt, spin e salto sono inaffidabili.

## Architettura delle prime due fasi

```mermaid
flowchart LR
  IMU[LSM6DSV16X]
  FW[Portenta_M7_firmware]
  FS[QSPI_LittleFS]
  PC[Python_tools]
  MET[Metriche_JSON]

  IMU -->|I2C_100Hz| FW
  FW -->|session.bin| FS
  FS -->|USB_dump| PC
  PC --> MET
  MET -.->|fase_successiva| FW
```

Flusso di lavoro voluto: **raccogliere in pista → scaricare via USB → sviluppare algoritmi sul PC → riportare sul firmware** solo ciò che è validato. Evita di debugare salti e cadute “alla cieca” sulla scheda.

Capacità QSPI (ordine di grandezza):

- Record binario: `uint32 t_ms` + 6 × `int16` = 16 byte/campione
- 100 Hz → ~1.6 kB/s → **~5.8 MB/ora**
- Con overhead filesystem restano circa **1.5–2 ore** di sessione prima del dump. Dopo ogni sessione: dump USB + erase.

## Layout repo proposto

Oggi `code/` è vuoto. Struttura da creare:

- [`code/firmware/ice_logger/`](../code/firmware/ice_logger/) — sketch/progetto PlatformIO Portenta H7 M7
- [`code/tools/`](../code/tools/) — parser binario, plot, metriche Python
- `code/data/` — sessioni grezze (da ignorare in git tranne 1–2 file di esempio)
- [`docs/`](.) — protocollo log, convenzione assi, note di test in pista

## Fase 0 — Bring-up hardware (lab)

1. Progetto firmware Arduino/PlatformIO, board `portenta_h7_m7`.
2. Verifica IMU: `WHO_AM_I`, range acc/gyro, ODR 100 Hz, stampa Serial.
3. Montare LittleFS sulla QSPI: create/write/read/delete di un file di test.
4. LED RGB Portenta come stato: idle / recording / errore / dump.
5. Pulsante GPIO (o comando Serial in lab) per start/stop: in pista USB non è usabile.

Libreria IMU consigliata: SparkFun LSM6DSV16X (o driver ST). Usare il **FIFO** dell’IMU appena il polling è stabile, per non perdere campioni.

## Fase 1 — Logger di sessione

Macchina a stati: `IDLE` → `RECORDING` → `IDLE`, più comando `DUMP` / `ERASE`.

File su flash, es. `/fs/sess_001.bin`:

- Header fisso: magic `ICE1`, versione, ODR, full-scale acc/gyro, unità, firmware git hash
- Stream packed little-endian: `t_ms, ax, ay, az, gx, gy, gz`
- All’avvio sessione: incrementare indice file; se lo spazio è insufficiente, non registrare e segnalare errore LED

Comandi USB Serial (lab e post-pista): `LIST`, `DUMP n` (hex/base64 o CSV), `ERASE`. Il dump deve essere riproducibile da uno script Python, non a mano dal monitor seriale.

Tool [`code/tools/parse_session.py`](../code/tools/parse_session.py): binario → CSV + plot accelerazione/giroscopio. Questo è il **criterio di done** della Fase 1: una sessione in lab (camminata/salto sul posto) produce un file che si apre e si plottà sul PC.

Protocollo in pista (minimo):

- Power-on → IMU OK → LED idle
- Click pulsante → recording
- Click → stop e flush
- In spogliatoio: USB dump, poi erase

## Fase 2 — Algoritmi deterministici (prima offline)

Implementare in Python su dati reali, con test su sessioni etichettate a mano (video telefono + timestamp). Poi, solo le metriche stabili, in C++ sul M7.

Priorità allineata al PoC, dalla più robusta alla più sensibile all’orientamento:

**Wave A — sessione (IMU grezzo basta)**

- Active vs Idle: soglia su `|a|` con isteresi e debounce
- Workload / Intensity: RMS di `|a| - g` a finestre di 1 s
- Stroke cadence: picchi periodici 0.5–3 Hz (acc orizzontale o gyro), cadenza in spinte/min

**Wave B — eventi di salto/caduta**

- Jump count + air time: intervallo di quasi-0 g (free-fall) chiuso da un picco di landing
- Jump height: `h = g * t_air² / 8` (stessa quota takeoff/landing; **non** doppia integrazione, troppo rumorosa)
- Landing impact: picco di `|a|` alla ricezione
- Fall detection: impatto alto + orientamento anomalo o assenza di ripresa del pattinaggio

**Wave C — richiede fusione d’assetto (complementary/Madgwick)**

- Spin RPM e rotazioni in volo (integrazione gyro yaw in aria)
- Blade tilt / edge depth (roll rispetto alla gravità quando si è sul ghiaccio)

Output per sessione: JSON con overview (tempi, salti, cadute, carico) e lista eventi (`t_start`, `t_end`, tipo, valore). È lo stesso schema che servirà in seguito a BLE/app.

## Cosa non fare ora

- TinyML e microfono I2S (FR05)
- App mobile completa (basta plot/JSON sul PC)
- Target batteria 2 settimane: la Portenta H7 non è l’ESP32-C3 della proposta; per il corso basta una sessione da 30–60 min a batteria Li-Po

Da non dimenticare per il voto IoT (consegna 17 dicembre): dopo le metriche, una **Fase 3** con BLE (summary a fine sessione) verso telefono/PC. Non entra in questo piano operativo, ma il prototipo finale deve mostrare nodo edge + trasmissione.

## Criteri di accettazione

- Fase 1: 10+ minuti @ 100 Hz su QSPI, dump USB, CSV/plot senza buchi evidenti
- Fase 2A: idle/active e cadence plausibili su una sessione di pattinaggio
- Fase 2B: conteggio salti e air time confrontabili con video (errore accettabile da quantificare nei test)
- Documentare range IMU, orientamento assi e limiti (es. altezza salto da air time)

## Todo

- [ ] Progetto firmware Portenta H7 M7: I2C LSM6DSV16X a 100 Hz, `WHO_AM_I`, LED stato, LittleFS su QSPI
- [ ] Logger binario ICE1 con start/stop, FIFO IMU, gestione spazio flash, comandi Serial `LIST`/`DUMP`/`ERASE`
- [ ] Tool Python `parse_session.py`: binario to CSV, plot acc/gyro, cartella `code/data/`
- [ ] Metriche offline Wave A: active/idle, workload RMS, stroke cadence
- [ ] Metriche offline Wave B: jump count, air time, height da `t_air`, landing impact, fall detection
- [ ] Metriche offline Wave C: Madgwick/complementary, spin RPM, rotazioni in volo, blade tilt
- [ ] Portare su firmware C++ solo le metriche validate, output JSON di sessione pronto per BLE futuro
