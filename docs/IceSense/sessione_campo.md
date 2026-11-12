# Sessione sul campo

Prima del ghiaccio, con la Portenta collegata al computer:

1. `python3 code/app/tools/inject_real_data.py flash usb`
2. `python3 code/app/tools/inject_real_data.py send`, poi scegli una cartella di `log/` e un file, oppure tutti in sequenza. Se il file è della sessione 3, lo script dice se salti e trottole coincidono con `code/app/tools/session3.json`.
3. `python3 code/app/tools/inject_real_data.py flash imu raw` solo quando il MPU-6886 è montato. Senza sensore questa prova non si fa.

## Sul ghiaccio

Firmware con la sorgente `imu` e il log grezzo acceso (`inject_real_data.py flash imu raw`), così restano sia il report sia `session.bin`.

All'inizio e alla fine, tre colpi di punta da fermo, visibili in camera e a distanza regolare (circa mezzo secondo). Il video è a 120 fps. I colpi finali chiudono anche l'allenamento e riaccendono la pagina.

Per ogni salto e ogni trottola, annotare:

- tipo (loop, toe loop, flip, lutz, waltz, salchow, Axel, trottola in piedi, seduta, angelo, altro);
- step-out o caduta, se c'è;
- l'ordine in cui sono stati pattinati.

Servono per misurare precisione e richiamo salto per salto, e per tarare la qualità dell'atterraggio, l'altezza del caso B e l'indice di affaticamento. Il caso B (waltz, Axel, salchow) resta segnato non affidabile finché quei voli non tornano col video.

L'accelerometro satura negli urti a ±16 g per asse. Il giroscopio è a ±2000 dps: se un asse va a fondo scala, i giri di quel tratto sono un limite inferiore.
