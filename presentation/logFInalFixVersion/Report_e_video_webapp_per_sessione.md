# Report e video della web app per sessione

Per ogni sessione reale sul ghiaccio: il report del motore finale (`code/app/lib`, come su `main`) e la web app registrata mentre si aggiorna in diretta, da affiancare ai video del pattinaggio nella presentazione.

## Cosa c'è in ogni cartella

Ogni cartella ha il nome del video del pattinaggio corrispondente.

| File | Contenuto |
| --- | --- |
| `report.json` | Il report completo, come la pagina lo scarica dalla scheda |
| `app_phone.mp4` | La web app in diretta con il layout del telefono (390 punti di larghezza, a 2×: 780 px) |
| `app_desktop.mp4` | La web app in diretta con il layout del computer (1280 punti di larghezza, a 1,5×: 1920 px) |
| `note.txt` | Allineamento col video del pattinaggio, e per ogni evento quando succede e quando compare nell'app |
| `live.json` | I dati che la pagina riceve in diretta, per rifare i video. Fuori da git: lo rigenera `prepare` |

## Come leggere i video dell'app

- **Pagina intera:** ogni video è alto quanto la pagina nel suo momento più lungo, quindi si vedono tutti i riquadri insieme, senza scorrere. L'altezza cambia da sessione a sessione: in session6_completa il telefono è 780×7880 e il computer 1920×3186. Nella presentazione si ritaglia la parte che serve. "Every jump" resta chiuso sui primi 6 salti, come all'apertura della pagina.
- **Tempo:** il secondo 0 del video dell'app è il secondo 0 del log. Alla fine i risultati restano a schermo 8 s.
- **Avvio e fine:** il motore gira come sulla scheda col sensore. Dove il log inizia coi tre colpi, l'allenamento parte dopo di loro (Start premuto prima); i tre colpi di fine chiudono l'allenamento.
- **Ritardo degli eventi:** un evento compare nell'app quando il motore lo conferma. Un salto circa 2.5 s dopo l'atterraggio, una trottola quando finisce. In `note.txt` ci sono entrambi i tempi.
- **Audio:** il doppio bip e la voce dell'app, nel momento in cui la pagina li annuncia. "Start training signal received" all'inizio, perché la pagina era in attesa dei colpi; "Stop training signal received" quando i tre colpi chiudono l'allenamento. La voce è quella inglese del Mac (Samantha).

## Sessioni

| Cartella | Log | Video del pattinaggio | Durata | Salti | Trottole | Cadute | Pause | Spinte |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `TestSession1/session1` | `session1.bin` | `session1.mp4` | 98 s | 4 | 4 | 0 | 0 | 11 |
| `TestSession1/session2` | `session2.bin` | `session2.mp4` | 396 s | 19 | 5 | 0 | 1 | 53 |
| `TestSession1/session3(1-2)` | `session 1-2.bin` | `session3(1-2).mp4` | 66 s | 0 | 0 | 0 | 1 | 5 |
| `TestSession1/Session3(3-4-5)` | `session3-4-5.bin` | `Session3(3-4-5).mp4` | 116 s | 0 | 0 | 0 | 1 | 28 |
| `TestSession1/Session3(6)` | `session6.bin` | `Session3(6).mp4` | 141 s | 0 | 5 | 1 | 0 | 8 |
| `TestSession1/Session3(7)` | `session7.bin` | `Session3(7).mp4` | 67 s | 4 | 0 | 0 | 0 | 11 |
| `TestSession1/Session3(8)` | `session8.bin` | `Session3(8).mp4` | 60 s | 4 | 0 | 0 | 0 | 10 |
| `TestSession1/Session3(9)` | `session9.bin` | `Session3(9).mp4` | 41 s | 6 | 0 | 0 | 0 | 5 |
| `TestSession1/Session3(10)` | `session10+2loop+salcokw.bin` | `Session3(10).mp4` | 107 s | 4 | 0 | 0 | 0 | 20 |
| `TestSession1/Session3(11)` | `session 11 extra spin.bin` | `Session3(11).mp4` | 70 s | 0 | 4 | 0 | 0 | 5 |
| `TestSession1/Session3(12)` | `session12.bin` | `Session3(12).mp4` | 61 s | 0 | 3 | 0 | 0 | 2 |
| `TestSession2/session1_1-4 (icesense-32)` | `icesense-32-raw.bin` | `session1_1_135709.mp4`, `session1_2_135752.mp4`, `session1_3_135817.mp4`, `session1_4_fine_140041.mp4` | 225 s | 5 | 2 | 0 | 0 | 33 |
| `TestSession2/session2_1-2 (icesense-33)` | `icesense-33-raw.bin` | `session2_1_start_140131.mp4`, `session2_2_140359.mp4` | 186 s | 2 | 1 | 0 | 1 | 21 |
| `TestSession2/session3_140638 (icesense-34)` | `icesense-34-raw.bin` | `session3_140638.mp4` | 205 s | 8 | 0 | 1 | 0 | 33 |
| `TestSession2/session4_granchio_141957` | `session 4 granchio.bin` | `session4_granchio_141957.mp4` | 39 s | 0 | 0 | 0 | 0 | 8 |
| `TestSession2/session5_waltz_falso_142553` | `wlatz falso session 5 .bin` | `session5_waltz_falso_142553.mp4` | 39 s | 0 | 0 | 0 | 0 | 3 |
| `TestSession2/session6_completa_143210` | `session6.bin` | `session6_completa_143210.mp4` | 885 s | 18 | 7 | 1 | 2 | 143 |

L'allineamento coi video del pattinaggio è in `note.txt` di ogni cartella:

- **TestSession2:** misurato (`log/RealLogs/TestSession2/confronto_video.md`).
- **TestSession1, session2 e Session3(6)–(12):** approssimato, ±1 s, da riverificare.
- **TestSession1 session1 e Session3(3-4-5), TestSession2 granchio e waltz falso:** mai misurato. La nota dice dove agganciarsi.

## Rifare tutto

Serve un Mac con Chrome e ffmpeg.

```sh
python3 _tools/make_presentation.py prepare   # report, live.json e note, pochi secondi
python3 _tools/make_presentation.py record    # i video, in tempo reale; WORKERS=3 ne fa 3 alla volta
```

`record` salta i video già presenti: `FORCE=1` li rifà. Gli strumenti in `_tools/` sono `live_replay.cpp`, compilato con le librerie del repo, e lo script che serve la pagina e la registra.
