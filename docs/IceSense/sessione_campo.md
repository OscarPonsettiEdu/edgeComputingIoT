# Sessione sul campo

Prima del ghiaccio, con la Portenta collegata al computer:

1. `python3 code/app/tools/inject_real_data.py flash usb`
2. `python3 code/app/tools/inject_real_data.py send`, poi scegli una cartella di `log/` e un file, oppure tutti in sequenza. Lo script avvia da solo l'allenamento al primo campione, quindi va bene per qualsiasi log, anche senza i tre tap. Se il file è della sessione 3, lo script dice se salti e trottole coincidono con `code/app/tools/session3.json`.
3. Prova dell'avvio con i tap, col telefono collegato alla rete `IceSense`: `python3 code/app/tools/stream_imu.py "log/firstRealLog/session3/session 1-2.bin" --da 35`. Premi Start training sul telefono. Dopo circa un secondo arrivano i tap del log, e il telefono deve suonare, dire "Start training signal received" e vibrare (su iPhone niente vibrazione). Con `--tap-fine` in coda al log arrivano altri tre tap reali: l'allenamento si chiude da solo e il telefono dice "Stop training signal received".
4. `python3 code/app/tools/inject_real_data.py flash imu raw` solo quando il MPU-6886 è montato. Senza sensore questa prova non si fa.

## Sul ghiaccio

Firmware con la sorgente `imu` e il log grezzo acceso (`inject_real_data.py flash imu raw`), così restano sia il report sia `session.bin`. Il Wi-Fi resta acceso per tutto l'allenamento (versione live).

1. Collega il telefono a `IceSense` (password `icesense`), apri `http://192.168.4.1` e premi Start training. La pagina mostra *Waiting for taps*. Tieni la pagina aperta e lo schermo acceso.
2. Sul ghiaccio, da fermi, tre colpi di punta a distanza regolare (circa mezzo secondo), visibili in camera. Il video è a 120 fps. Mezzo secondo dopo il terzo colpo l'allenamento parte e il telefono lo annuncia.
3. Alla fine, da fermi, altri tre colpi di punta: l'allenamento si chiude e il telefono dice "Stop training signal received". Funziona anche Stop training sulla pagina. I colpi finali servono anche a sincronizzare il video con il log grezzo.

Per ogni salto e ogni trottola, annotare:

- tipo (loop, toe loop, flip, lutz, waltz, salchow, Axel, trottola in piedi, seduta, angelo, altro);
- step-out o caduta, se c'è;
- l'ordine in cui sono stati pattinati.

Servono per misurare precisione e richiamo salto per salto. Nel caso B (waltz, Axel, salchow) il pattino strumentato è già in aria prima dello stacco, quindi volo e altezza non si misurano: il report tiene solo quanto il pattino resta in aria.

L'accelerometro satura negli urti a ±16 g per asse, e i colpi di punta lo saturano sempre. Il giroscopio è a ±2000 dps: se un asse va a fondo scala, i giri di quel tratto sono un limite inferiore.
