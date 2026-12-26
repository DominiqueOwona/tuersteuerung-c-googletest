/**
 * Steuerung einer automatischen Schiebetür.
 *
 * Kein dynamischer Speicher, keine globalen Variablen, keine Gleitkommazahlen.
 * Die Hauptschleife ruft tuer_schritt() regelmässig auf, Sensoren melden sich
 * über die übrigen Funktionen. Anforderungen: SPEZIFIKATION.md
 */
#ifndef TUER_H
#define TUER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TUER_OFFENHALTEZEIT_MIN_MS 1000u
#define TUER_OFFENHALTEZEIT_MAX_MS 60000u
#define TUER_TEMPERATUR_MIN_ZEHNTEL (-200) /* -20,0 Grad */
#define TUER_TEMPERATUR_MAX_ZEHNTEL 500    /* +50,0 Grad */
#define TUER_MAX_HINDERNISSE 3u

typedef enum {
    TUER_OK = 0,
    TUER_FEHLER_PARAMETER, /* Nullzeiger oder unbekannter Wert */
    TUER_FEHLER_BEREICH,   /* Wert ausserhalb der Grenzen */
    TUER_ABGELEHNT         /* im aktuellen Zustand nicht erlaubt */
} tuer_status_t;

typedef enum { TUER_GESCHLOSSEN, TUER_OEFFNET, TUER_OFFEN, TUER_SCHLIESST, TUER_STOERUNG } tuer_zustand_t;
typedef enum { TUER_AUTOMATIK, TUER_NACHT } tuer_betriebsart_t;
typedef enum { TUER_KEINE_STOERUNG, TUER_STOERUNG_HINDERNIS, TUER_STOERUNG_TEMPERATUR, TUER_STOERUNG_MOTOR } tuer_stoerung_t;
typedef enum { TUER_MOTOR_STOPP, TUER_MOTOR_AUF, TUER_MOTOR_ZU } tuer_motor_t;
typedef enum { TUER_ENDSCHALTER_OFFEN, TUER_ENDSCHALTER_GESCHLOSSEN } tuer_endschalter_t;

/** Zugang zur Hardware. In den Tests durch eine Simulation ersetzt. */
typedef struct {
    void *kontext;
    uint32_t (*zeit_ms)(void *kontext); /* läuft nach 2^32 ms über */
    void (*motor)(void *kontext, tuer_motor_t befehl);
} tuer_hal_t;

typedef struct {
    uint32_t offenhaltezeit_ms;
    uint32_t laufzeit_max_ms;
} tuer_konfiguration_t;

/** Zustand einer Tür. Der Aufrufer legt ihn an, die Felder gehören der Steuerung. */
typedef struct {
    tuer_hal_t hal;
    tuer_konfiguration_t konfiguration;
    tuer_zustand_t zustand;
    tuer_betriebsart_t betriebsart;
    tuer_stoerung_t stoerung;
    tuer_motor_t motor;
    uint32_t phase_beginn_ms;
    uint32_t zyklen;
    uint8_t hindernisse;
    int16_t temperatur_zehntel;
    bool lichtschranke_belegt;
    bool ganz_offen;
} tuer_t;

tuer_status_t tuer_init(tuer_t *tuer, const tuer_hal_t *hal, const tuer_konfiguration_t *konfiguration);
tuer_status_t tuer_schritt(tuer_t *tuer);

tuer_status_t tuer_bewegung(tuer_t *tuer);
tuer_status_t tuer_badge(tuer_t *tuer);
tuer_status_t tuer_lichtschranke(tuer_t *tuer, bool belegt);
tuer_status_t tuer_endschalter(tuer_t *tuer, tuer_endschalter_t schalter);
tuer_status_t tuer_temperatur(tuer_t *tuer, int16_t zehntel_grad);
tuer_status_t tuer_betriebsart(tuer_t *tuer, tuer_betriebsart_t art);
tuer_status_t tuer_quittieren(tuer_t *tuer);

#ifdef __cplusplus
}
#endif

#endif
