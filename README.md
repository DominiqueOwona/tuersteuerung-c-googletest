# Türsteuerung in C, getestet mit GoogleTest

Übungsprojekt zum Testen von hardwarenaher Software. Die Steuerung einer automatischen Schiebetür ist in C11 geschrieben, die Tests
in C++17 mit GoogleTest und GoogleMock. Es gibt keine echte Hardware: Uhr und Motor werden in den Tests ersetzt.

Das Thema ist dasselbe wie in [tuersteuerung-pytest](https://github.com/DominiqueOwona/tuersteuerung-pytest). Hier geht es um Fragen, die in Python
nicht vorkommen: Zeitzähler mit Überlauf, Endschalter, blockierter Motor, Nullzeiger.

## Ergebnis
| Prüfung | Stand 26.12.2026 |
|---|---|
| Tests | 45 zu 14 Anforderungen, alle bestanden |
| Abdeckung von `src/tuer.c` | 100 % der Zeilen, 96 % der Zweige |
| Gegenprobe | 17 eingebaute Fehler, 17 gefunden |
| Übersetzung | ohne Warnungen mit `-Wall -Wextra -Wpedantic -Wconversion -Wshadow` |
| Pipeline | grün, mit Speicher- und Überlaufprüfung (AddressSanitizer, UBSan) und statischer Analyse (cppcheck) |

## Aufbau
- `SPEZIFIKATION.md`: Anforderungen REQ-01 bis REQ-14
- `include/tuer.h`, `src/tuer.c`: die Steuerung, ohne dynamischen Speicher und ohne Gleitkommazahlen
- `tests/tuer_test.cpp`: Tests, deren Name mit der Nummer der Anforderung beginnt
- `tests/motor_reihenfolge_test.cpp`: Reihenfolge der Motorbefehle mit GoogleMock
- `werkzeuge/gegenprobe.py`: baut fehlerhafte Fassungen und prüft, ob die Tests sie erkennen

## Ausführen
Nötig sind CMake, Ninja, GCC und Python. GoogleTest lädt CMake beim ersten Bau.
```shell
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
python werkzeuge/gegenprobe.py
```

## Beispiel: Überlauf des Zeitzählers
Ein 32-Bit-Zähler in Millisekunden beginnt nach rund 49,7 Tagen wieder bei 0. Ein Vergleich wie «jetzt grösser als Startzeit plus Dauer»
versagt dann. Die Steuerung rechnet deshalb mit der Differenz vorzeichenloser Zahlen. Die Tests zu REQ-12 starten die Uhr eine Sekunde
vor dem Überlauf.

## Grenzen
- Steuerung, Tests und eingebaute Fehler stammen von derselben Person. Die Gegenprobe zeigt, dass die Tests diese 17 Fehler erkennen, mehr nicht.
- Unterbrechungen (Interrupts), Zeitverhalten und elektrische Störungen sind nicht getestet. Dafür braucht es die Zielhardware.
- Die Spezifikation ist erfunden und ersetzt keine Norm für automatische Türen.
