#include "tuer.h"

#include <stddef.h>

static uint32_t jetzt(const tuer_t *tuer)
{
    return tuer->hal.zeit_ms(tuer->hal.kontext);
}

/* Die Differenz vorzeichenloser Zahlen stimmt auch dann, wenn der Zähler übergelaufen ist. */
static uint32_t dauer_der_phase(const tuer_t *tuer)
{
    return jetzt(tuer) - tuer->phase_beginn_ms;
}

static void motor(tuer_t *tuer, tuer_motor_t befehl)
{
    if (tuer->motor == befehl) {
        return;
    }
    if (tuer->motor != TUER_MOTOR_STOPP && befehl != TUER_MOTOR_STOPP) {
        tuer->hal.motor(tuer->hal.kontext, TUER_MOTOR_STOPP);
    }
    tuer->hal.motor(tuer->hal.kontext, befehl);
    tuer->motor = befehl;
}

static void wechsle(tuer_t *tuer, tuer_zustand_t zustand, tuer_motor_t befehl)
{
    tuer->zustand = zustand;
    tuer->phase_beginn_ms = jetzt(tuer);
    motor(tuer, befehl);
}

static void stoerung(tuer_t *tuer, tuer_stoerung_t grund)
{
    /* Bei einem Motorfehler nicht weiterfahren, sonst den Fluchtweg öffnen. */
    const bool auffahren = (grund != TUER_STOERUNG_MOTOR) && !tuer->ganz_offen;
    tuer->stoerung = grund;
    wechsle(tuer, TUER_STOERUNG, auffahren ? TUER_MOTOR_AUF : TUER_MOTOR_STOPP);
}

static void oeffnen(tuer_t *tuer)
{
    if (tuer->zustand == TUER_GESCHLOSSEN || tuer->zustand == TUER_SCHLIESST) {
        wechsle(tuer, TUER_OEFFNET, TUER_MOTOR_AUF);
    } else if (tuer->zustand == TUER_OFFEN) {
        tuer->phase_beginn_ms = jetzt(tuer);
    }
}

static bool temperatur_zulaessig(int16_t zehntel_grad)
{
    return zehntel_grad >= TUER_TEMPERATUR_MIN_ZEHNTEL && zehntel_grad <= TUER_TEMPERATUR_MAX_ZEHNTEL;
}

tuer_status_t tuer_init(tuer_t *tuer, const tuer_hal_t *hal, const tuer_konfiguration_t *konfiguration)
{
    if (tuer == NULL || hal == NULL || konfiguration == NULL || hal->zeit_ms == NULL || hal->motor == NULL) {
        return TUER_FEHLER_PARAMETER;
    }
    if (konfiguration->offenhaltezeit_ms < TUER_OFFENHALTEZEIT_MIN_MS ||
        konfiguration->offenhaltezeit_ms > TUER_OFFENHALTEZEIT_MAX_MS || konfiguration->laufzeit_max_ms == 0u) {
        return TUER_FEHLER_BEREICH;
    }
    *tuer = (tuer_t){
        .hal = *hal,
        .konfiguration = *konfiguration,
        .zustand = TUER_GESCHLOSSEN,
        .betriebsart = TUER_AUTOMATIK,
        .stoerung = TUER_KEINE_STOERUNG,
        .motor = TUER_MOTOR_STOPP,
        .temperatur_zehntel = 200,
    };
    /* Nach einem Neustart ist unbekannt, was der Motor gerade tut. */
    tuer->hal.motor(tuer->hal.kontext, TUER_MOTOR_STOPP);
    return TUER_OK;
}

tuer_status_t tuer_schritt(tuer_t *tuer)
{
    if (tuer == NULL) {
        return TUER_FEHLER_PARAMETER;
    }
    const uint32_t dauer = dauer_der_phase(tuer);

    switch (tuer->zustand) {
    case TUER_OEFFNET:
    case TUER_SCHLIESST:
        if (dauer > tuer->konfiguration.laufzeit_max_ms) {
            stoerung(tuer, TUER_STOERUNG_MOTOR);
        }
        break;
    case TUER_OFFEN:
        if (!tuer->lichtschranke_belegt && dauer >= tuer->konfiguration.offenhaltezeit_ms) {
            tuer->ganz_offen = false;
            wechsle(tuer, TUER_SCHLIESST, TUER_MOTOR_ZU);
        }
        break;
    case TUER_STOERUNG:
        if (tuer->motor == TUER_MOTOR_AUF && dauer > tuer->konfiguration.laufzeit_max_ms) {
            stoerung(tuer, TUER_STOERUNG_MOTOR);
        }
        break;
    case TUER_GESCHLOSSEN:
    default:
        break;
    }
    return TUER_OK;
}

tuer_status_t tuer_bewegung(tuer_t *tuer)
{
    if (tuer == NULL) {
        return TUER_FEHLER_PARAMETER;
    }
    if (tuer->zustand == TUER_STOERUNG || tuer->betriebsart == TUER_NACHT) {
        return TUER_ABGELEHNT;
    }
    oeffnen(tuer);
    return TUER_OK;
}

tuer_status_t tuer_badge(tuer_t *tuer)
{
    if (tuer == NULL) {
        return TUER_FEHLER_PARAMETER;
    }
    if (tuer->zustand == TUER_STOERUNG) {
        return TUER_ABGELEHNT;
    }
    oeffnen(tuer);
    return TUER_OK;
}

tuer_status_t tuer_lichtschranke(tuer_t *tuer, bool belegt)
{
    if (tuer == NULL) {
        return TUER_FEHLER_PARAMETER;
    }
    const bool war_belegt = tuer->lichtschranke_belegt;
    tuer->lichtschranke_belegt = belegt;

    if (belegt && tuer->zustand == TUER_SCHLIESST) {
        tuer->hindernisse++;
        if (tuer->hindernisse >= TUER_MAX_HINDERNISSE) {
            stoerung(tuer, TUER_STOERUNG_HINDERNIS);
        } else {
            wechsle(tuer, TUER_OEFFNET, TUER_MOTOR_AUF);
        }
    } else if (war_belegt && !belegt && tuer->zustand == TUER_OFFEN) {
        tuer->phase_beginn_ms = jetzt(tuer);
    }
    return TUER_OK;
}

tuer_status_t tuer_endschalter(tuer_t *tuer, tuer_endschalter_t schalter)
{
    if (tuer == NULL) {
        return TUER_FEHLER_PARAMETER;
    }
    if (schalter == TUER_ENDSCHALTER_OFFEN && tuer->zustand == TUER_OEFFNET) {
        tuer->ganz_offen = true;
        wechsle(tuer, TUER_OFFEN, TUER_MOTOR_STOPP);
        return TUER_OK;
    }
    if (schalter == TUER_ENDSCHALTER_OFFEN && tuer->zustand == TUER_STOERUNG && tuer->motor == TUER_MOTOR_AUF) {
        tuer->ganz_offen = true;
        motor(tuer, TUER_MOTOR_STOPP);
        return TUER_OK;
    }
    if (schalter == TUER_ENDSCHALTER_GESCHLOSSEN && tuer->zustand == TUER_SCHLIESST) {
        tuer->zyklen++;
        tuer->hindernisse = 0u;
        wechsle(tuer, TUER_GESCHLOSSEN, TUER_MOTOR_STOPP);
        return TUER_OK;
    }
    return TUER_ABGELEHNT; /* Schalter passt nicht zur Bewegung, zum Beispiel beim Prellen */
}

tuer_status_t tuer_temperatur(tuer_t *tuer, int16_t zehntel_grad)
{
    if (tuer == NULL) {
        return TUER_FEHLER_PARAMETER;
    }
    tuer->temperatur_zehntel = zehntel_grad;
    if (!temperatur_zulaessig(zehntel_grad) && tuer->zustand != TUER_STOERUNG) {
        stoerung(tuer, TUER_STOERUNG_TEMPERATUR);
    }
    return TUER_OK;
}

tuer_status_t tuer_betriebsart(tuer_t *tuer, tuer_betriebsart_t art)
{
    if (tuer == NULL || (art != TUER_AUTOMATIK && art != TUER_NACHT)) {
        return TUER_FEHLER_PARAMETER;
    }
    tuer->betriebsart = art;
    return TUER_OK;
}

tuer_status_t tuer_quittieren(tuer_t *tuer)
{
    if (tuer == NULL) {
        return TUER_FEHLER_PARAMETER;
    }
    if (tuer->zustand != TUER_STOERUNG || tuer->lichtschranke_belegt ||
        !temperatur_zulaessig(tuer->temperatur_zehntel)) {
        return TUER_ABGELEHNT;
    }
    tuer->stoerung = TUER_KEINE_STOERUNG;
    tuer->hindernisse = 0u;
    if (tuer->ganz_offen) {
        wechsle(tuer, TUER_OFFEN, TUER_MOTOR_STOPP);
    } else {
        wechsle(tuer, TUER_OEFFNET, TUER_MOTOR_AUF);
    }
    return TUER_OK;
}
