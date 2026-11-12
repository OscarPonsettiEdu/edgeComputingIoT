# Sessione sul campo

Prima del ghiaccio, con la Portenta collegata al computer:

1. `python3 code/app/tools/flash.py usb`
2. `python3 code/app/tools/replay_usb.py code/app/test/golden/synth/jump-a.bin --check` non ha una voce nel golden di sessione: per gli scenari sintetici basta che il report stampi un salto. Per un log vero: `python3 code/app/tools/replay_usb.py "log/firstRealLog/session3/session7.bin" --check`
3. Il numero di salti e di trottole deve coincidere con `code/app/test/golden/session3.json`.
4. `python3 code/app/tools/flash.py imu raw` solo quando il MPU-6886 è montato. Senza sensore questa prova non si fa.

## Sul ghiaccio

Firmware con la sorgente `imu` e il log grezzo acceso (`flash.py imu raw`), così restano sia il report sia `session.bin`.

All'inizio e alla fine, tre colpi di punta da fermo, visibili in camera e a distanza regolare (circa mezzo secondo). Il video è a 120 fps. I colpi finali chiudono anche l'allenamento e riaccendono la pagina.

Per ogni salto e ogni trottola, annotare:

- tipo (loop, toe loop, flip, lutz, waltz, salchow, Axel, trottola in piedi, seduta, angelo, altro);
- step-out o caduta, se c'è;
- l'ordine in cui sono stati pattinati.

Servono per misurare precisione e richiamo salto per salto, e per tarare la qualità dell'atterraggio, l'altezza del caso B e l'indice di affaticamento. Il caso B (waltz, Axel, salchow) resta segnato non affidabile finché quei voli non tornano col video.

L'accelerometro satura negli urti a ±16 g per asse. Il giroscopio è a ±2000 dps: se un asse va a fondo scala, i giri di quel tratto sono un limite inferiore.
