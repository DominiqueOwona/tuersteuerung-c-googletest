"""Gegenprobe: Finden die Tests eingebaute Fehler?

Baut nacheinander fehlerhafte Fassungen von src/tuer.c und führt alle Tests aus.
Ein Fehler gilt nur dann als gefunden, wenn ein Test der zugehörigen Anforderung scheitert.
Vorher das Projekt normal bauen. Aufruf: python werkzeuge/gegenprobe.py
"""
import pathlib
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

WURZEL = pathlib.Path(__file__).resolve().parent.parent
BAU = WURZEL / "build"

# Nummer, Anforderung, Beschreibung, richtiger Text, falscher Text
FEHLER = [
    ("F01", "REQ02", "Motor läuft am Endschalter weiter", "wechsle(tuer, TUER_OFFEN, TUER_MOTOR_STOPP);\n        return TUER_OK;", "wechsle(tuer, TUER_OFFEN, TUER_MOTOR_AUF);\n        return TUER_OK;"),
    ("F02", "REQ03", "Untergrenze nicht eingeschlossen", "offenhaltezeit_ms < TUER_OFFENHALTEZEIT_MIN_MS", "offenhaltezeit_ms <= TUER_OFFENHALTEZEIT_MIN_MS"),
    ("F03", "REQ03", "Obergrenze nicht eingeschlossen", "offenhaltezeit_ms > TUER_OFFENHALTEZEIT_MAX_MS", "offenhaltezeit_ms >= TUER_OFFENHALTEZEIT_MAX_MS"),
    ("F04", "REQ04", "Offenhaltezeit 1 ms zu lang", "dauer >= tuer->konfiguration.offenhaltezeit_ms", "dauer > tuer->konfiguration.offenhaltezeit_ms"),
    ("F05", "REQ04", "Zyklus wird nicht gezählt", "tuer->zyklen++;", ""),
    ("F06", "REQ05", "Bewegung verlängert die Offenhaltezeit nicht", "} else if (tuer->zustand == TUER_OFFEN) {\n        tuer->phase_beginn_ms = jetzt(tuer);\n    }\n}", "}\n}"),
    ("F07", "REQ06", "Belegte Lichtschranke wird bei offener Tür übersehen", "!tuer->lichtschranke_belegt && dauer", "dauer"),
    ("F08", "REQ07", "Störung erst beim vierten Hindernis", "tuer->hindernisse >= TUER_MAX_HINDERNISSE", "tuer->hindernisse > TUER_MAX_HINDERNISSE"),
    ("F09", "REQ07", "Zählung wird beim Schliessen nicht zurückgesetzt", "tuer->zyklen++;\n        tuer->hindernisse = 0u;", "tuer->zyklen++;"),
    ("F10", "REQ08", "Bewegung öffnet auch nachts", " || tuer->betriebsart == TUER_NACHT", ""),
    ("F11", "REQ09", "Laufzeitüberwachung 1 ms zu früh", "if (dauer > tuer->konfiguration.laufzeit_max_ms) {", "if (dauer >= tuer->konfiguration.laufzeit_max_ms) {"),
    ("F12", "REQ09", "Motor fährt trotz Motorfehler weiter", "(grund != TUER_STOERUNG_MOTOR) && ", ""),
    ("F13", "REQ10", "Obergrenze der Temperatur nicht eingeschlossen", "zehntel_grad <= TUER_TEMPERATUR_MAX_ZEHNTEL", "zehntel_grad < TUER_TEMPERATUR_MAX_ZEHNTEL"),
    ("F14", "REQ11", "Quittieren trotz belegter Lichtschranke", "tuer->zustand != TUER_STOERUNG || tuer->lichtschranke_belegt ||", "tuer->zustand != TUER_STOERUNG ||"),
    ("F15", "REQ12", "Zeitvergleich scheitert beim Überlauf", "return jetzt(tuer) - tuer->phase_beginn_ms;", "return jetzt(tuer) < tuer->phase_beginn_ms ? 0u : jetzt(tuer) - tuer->phase_beginn_ms;"),
    ("F16", "REQ13", "Fehlende Motorfunktion wird nicht erkannt", " || hal->motor == NULL", ""),
    ("F17", "REQ14", "Richtungswechsel ohne Stopp", "tuer->motor != TUER_MOTOR_STOPP && befehl != TUER_MOTOR_STOPP", "false"),
]


def ausfuehren(*befehl):
    return subprocess.run([str(b) for b in befehl], capture_output=True, text=True, encoding="utf-8", errors="replace")


def bauen_und_testen(name, quelltext):
    """Übersetzt nur die Steuerung neu, bindet die fertigen Tests dazu und gibt die gescheiterten Tests zurück.
    Ein Absturz zählt für den zuletzt gestarteten Test."""
    ordner = BAU / "gegenprobe"
    ordner.mkdir(exist_ok=True)
    quelle, objekt, programm = ordner / f"{name}.c", ordner / f"{name}.o", ordner / f"{name}.exe"
    quelle.write_text(quelltext, encoding="utf-8", newline="\n")
    tests = sorted((BAU / "CMakeFiles" / "tuer_tests.dir" / "tests").glob("*.o*"))
    bibliotheken = [BAU / "lib" / f"lib{b}.a" for b in ("gmock_main", "gmock", "gtest")]
    statisch = ["-static"] if sys.platform == "win32" else ["-pthread"]
    for befehl in (["gcc", "-std=c11", "-I", WURZEL / "include", "-c", quelle, "-o", objekt],
                   ["g++", *tests, objekt, *bibliotheken, *statisch, "-o", programm]):
        bau = ausfuehren(*befehl)
        if bau.returncode:
            sys.exit(f"{name}: Der Bau ist gescheitert.\n{bau.stderr}")
    lauf = ausfuehren(programm)
    gescheitert = set(re.findall(r"\[  FAILED  \] ([\w/]+\.[\w/]+)", lauf.stdout))
    if lauf.returncode and not gescheitert:
        gescheitert = {re.findall(r"\[ RUN      \] ([\w/.]+)", lauf.stdout)[-1]}
    return gescheitert


def main():
    if not (BAU / "lib").exists():
        sys.exit("Zuerst bauen: cmake -S . -B build -G Ninja, dann cmake --build build")
    original = (WURZEL / "src" / "tuer.c").read_text(encoding="utf-8")
    for nummer, _, _, richtig, _ in FEHLER:
        if original.count(richtig) != 1:
            sys.exit(f"{nummer}: Die Textstelle kommt nicht genau einmal vor.")
    if bauen_und_testen("original", original):
        sys.exit("Schon die richtige Fassung besteht die Tests nicht.")
    print("Richtige Fassung: alle Tests bestanden")

    with ThreadPoolExecutor(max_workers=4) as pool:
        ergebnisse = list(pool.map(lambda f: bauen_und_testen(f[0], original.replace(f[3], f[4])), FEHLER))

    uebersehen = 0
    for (nummer, req, text, _, _), gescheitert in zip(FEHLER, ergebnisse):
        gefunden = any(req in name for name in gescheitert)
        uebersehen += not gefunden
        print(f"{nummer} {req} {'gefunden ' if gefunden else 'ÜBERSEHEN'} {text} ({len(gescheitert)} Tests gescheitert)")
    print(f"{len(FEHLER) - uebersehen} von {len(FEHLER)} Fehlern gefunden")
    return 1 if uebersehen else 0


if __name__ == "__main__":
    sys.exit(main())
