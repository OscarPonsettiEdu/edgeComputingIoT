# Errori del motore in TestSession2

Video → log: `session1_3` log = video + 77.4 s · `session2_2` log = video + 142.8 s · `session3` log = video − 13.5 s · `session6_completa` log = video − 1.0 s.

| Video | Log | Cosa succede | Prima | Ora | Perché |
| --- | --- | --- | --- | --- | --- |
| S6 12:46.8 | 765.8 | toe loop subito dopo la trottola | mancato | ✓ toe loop | la finestra di 4 s dopo una trottola scartava tutto; ora entra un loop/toe loop che atterra ≥ 0.8 s dopo la fine della trottola |
| S6 13:26.3 | 805.5 | toe loop sul piede sbagliato e caduta | mancata | ✓ caduta (a 807.3) | bug: gli impatti vicini a una trottola non arrivavano al controllo cadute |
| S3 1:27.8 | ~74 | waltz finito in caduta | mancata | ✓ caduta (a 75.5) | gli impatti senza la rotazione di un salto non arrivavano al controllo cadute |
| S1 1:37.5 | ~175 | caduta, si rialza subito | mancata | mancata | il pattino resta inclinato troppo poco (19% del tempo, ne serve il 60%) |
| S6 9:44, 10:26 | 583.2, 625.5 | trottole larghe | sedute | ✓ in piedi | l'inclinazione misurata con la gravità è falsata in rotazione; ora conta anche l'asse di rotazione |
| S5 (tutto il video) | 10.6–32.4 | 10 cambi di piede | 10 waltz | ✓ nessun salto | in un salto il corpo vola e il pattino libero scende sotto 1.3 g; in un passo no |
| S6 4:37.9 | 276.9 | primo loop, basso e sottoruotato | mancato | mancato | 294° di rotazione (servono 320) e ~0.15 s in aria |
| S6 7:08.0, 7:37.3 | 427.0, 456.3 | flip | waltz + loop, waltz | uguale | il motore non ha il tipo flip |

Tutto provato sui 17 log reali: cambia solo quello in tabella, più il passo d'entrata del brutto flip della sessione 2 vecchia (274.4 s), che non conta più. `check_taps.py` passa, il firmware compila.

Altezze: invariate. Su 19 loop di 4 giornate il volo del motore supera il tempo in aria della lama sempre di 0.10 s (±0.018): la misura è coerente. Sui due loop misurati al frame (sessione 3 vecchia; S6 4:47.30–4:47.64) il motore dà +0.02 s, circa +1.5 cm. Toe loop della sessione 3 vecchia: nessun errore.

Falcate: invariate. Ogni falcata del motore che si vede sul video corrisponde a un'alzata vera del pattino col sensore (S6 2:16–2:35, 13:59–14:11). Spinte lente: 8 invece di 10, perché dopo 1:41 il pattino sinistro non tocca il ghiaccio per 11 s (vibrazione della lama a zero). Spinte veloci: 7 invece di 10; all'inizio ci sono 4 appoggi di 0.1–0.4 s che il motore tratta come passi (sotto 0.5 s). Spinte finali: 10 su 10.

Pause: invariate e giuste (0–22 s e 10:07–10:17 del video). "6 s ferma" e "3 s ferma" non sono pause: una pausa dura almeno 10 s.
