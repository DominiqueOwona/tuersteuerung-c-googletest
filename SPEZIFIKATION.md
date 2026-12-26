# Spezifikation: Türsteuerung für einen Mikrocontroller

Testobjekt: `src/tuer.c`. Die Hardware ist simuliert. Motor und Uhr erreicht die Steuerung nur über `tuer_hal_t`.

| ID | Anforderung |
|---|---|
| REQ-01 | Nach der Initialisierung ist die Tür geschlossen, die Betriebsart ist Automatik, der Zykluszähler steht auf 0 und der Motor steht. |
| REQ-02 | Eine Bewegung in der Betriebsart Automatik öffnet die Tür. Am Endschalter «offen» stoppt der Motor. |
| REQ-03 | Die Offenhaltezeit ist von 1000 bis 60 000 ms einstellbar, beide Grenzen eingeschlossen. Andere Werte werden abgelehnt. |
| REQ-04 | Nach Ablauf der Offenhaltezeit schliesst die Tür. Am Endschalter «geschlossen» stoppt der Motor, und der Zykluszähler steigt um 1. |
| REQ-05 | Eine Bewegung während des Schliessens öffnet die Tür wieder. Ist die Tür offen, beginnt die Offenhaltezeit neu. |
| REQ-06 | Eine belegte Lichtschranke während des Schliessens öffnet die Tür wieder. Ist die Tür offen, bleibt sie offen. Die Offenhaltezeit beginnt, sobald die Lichtschranke frei ist. |
| REQ-07 | Das dritte Hindernis in Folge führt zur Störung «Hindernis». Vollständiges Schliessen setzt die Zählung zurück. |
| REQ-08 | Im Nachtbetrieb öffnet nur ein Badge. Bewegungen werden ignoriert. |
| REQ-09 | Erreicht die Tür den Endschalter nicht innerhalb der maximalen Laufzeit, stoppt der Motor sofort, und es gilt die Störung «Motor». |
| REQ-10 | Zulässig sind −20,0 bis +50,0 °C, beide Grenzen eingeschlossen. Ausserhalb gilt die Störung «Temperatur». |
| REQ-11 | Bei den Störungen «Hindernis» und «Temperatur» fährt die Tür auf (Fluchtweg). Bewegung und Badge bleiben ohne Wirkung. Quittieren gelingt nur bei zulässiger Temperatur und freier Lichtschranke. |
| REQ-12 | Der Überlauf des 32-Bit-Zeitzählers nach rund 49,7 Tagen verändert keine Zeitmessung. |
| REQ-13 | Ungültige Aufrufe (Nullzeiger, unvollständige Hardware-Schnittstelle, unbekannte Betriebsart) liefern einen Fehlercode und ändern den Zustand nicht. |
| REQ-14 | Vor jedem Richtungswechsel erhält der Motor zuerst den Befehl «Stopp». |
