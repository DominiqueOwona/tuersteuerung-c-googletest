// Anforderungsbasierte Tests für src/tuer.c. Jeder Testname beginnt mit der Nummer der Anforderung.
#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "tuer.h"

namespace {

constexpr uint32_t OFFENHALTEZEIT = 5000;
constexpr uint32_t LAUFZEIT_MAX = 4000;

// Ersetzt Uhr und Motor. Die Zeit läuft nur, wenn der Test sie weiterstellt.
struct Hardware {
    uint32_t zeit = 0;
    std::vector<tuer_motor_t> befehle;

    tuer_hal_t hal() {
        return {this,
                [](void *k) { return static_cast<Hardware *>(k)->zeit; },
                [](void *k, tuer_motor_t b) { static_cast<Hardware *>(k)->befehle.push_back(b); }};
    }
};

class Tuer : public ::testing::Test {
protected:
    Hardware hw;
    tuer_t tuer{};

    void SetUp() override { starte(0); }

    void starte(uint32_t zeit) {
        hw.zeit = zeit;
        const tuer_hal_t hal = hw.hal();
        const tuer_konfiguration_t k{OFFENHALTEZEIT, LAUFZEIT_MAX};
        ASSERT_EQ(tuer_init(&tuer, &hal, &k), TUER_OK);
    }
    void warte(uint32_t ms) {
        hw.zeit += ms;
        ASSERT_EQ(tuer_schritt(&tuer), TUER_OK);
    }
    tuer_motor_t motor() const { return hw.befehle.back(); }

    void bringeAuf() {
        ASSERT_EQ(tuer_badge(&tuer), TUER_OK);
        ASSERT_EQ(tuer_endschalter(&tuer, TUER_ENDSCHALTER_OFFEN), TUER_OK);
        ASSERT_EQ(tuer.zustand, TUER_OFFEN);
    }
    void bringeZumSchliessen() {
        if (tuer.zustand == TUER_GESCHLOSSEN) bringeAuf();
        warte(OFFENHALTEZEIT);
        ASSERT_EQ(tuer.zustand, TUER_SCHLIESST);
    }
    // Ein Hindernis beim Schliessen, danach ist die Tür wieder offen.
    void hindernis() {
        bringeZumSchliessen();
        tuer_lichtschranke(&tuer, true);
        tuer_lichtschranke(&tuer, false);
        if (tuer.zustand == TUER_OEFFNET) tuer_endschalter(&tuer, TUER_ENDSCHALTER_OFFEN);
    }
};

TEST_F(Tuer, REQ01_StartzustandNachInitialisierung) {
    EXPECT_EQ(tuer.zustand, TUER_GESCHLOSSEN);
    EXPECT_EQ(tuer.betriebsart, TUER_AUTOMATIK);
    EXPECT_EQ(tuer.zyklen, 0u);
    EXPECT_EQ(hw.befehle, std::vector<tuer_motor_t>{TUER_MOTOR_STOPP});
}

TEST_F(Tuer, REQ01_GeschlosseneTuerBleibtOhneAnlassStehen) {
    tuer_lichtschranke(&tuer, true);
    tuer_lichtschranke(&tuer, false);
    warte(10 * OFFENHALTEZEIT);
    EXPECT_EQ(tuer.zustand, TUER_GESCHLOSSEN);
    EXPECT_EQ(motor(), TUER_MOTOR_STOPP);
}

TEST_F(Tuer, REQ02_FalscherEndschalterBeendetDieBewegungNicht) {
    tuer_bewegung(&tuer);
    EXPECT_EQ(tuer_endschalter(&tuer, TUER_ENDSCHALTER_GESCHLOSSEN), TUER_ABGELEHNT);
    EXPECT_EQ(tuer.zustand, TUER_OEFFNET);
    EXPECT_EQ(tuer.zyklen, 0u);
}

TEST_F(Tuer, REQ02_BewegungOeffnetUndEndschalterStoppt) {
    EXPECT_EQ(tuer_bewegung(&tuer), TUER_OK);
    EXPECT_EQ(tuer.zustand, TUER_OEFFNET);
    EXPECT_EQ(motor(), TUER_MOTOR_AUF);

    EXPECT_EQ(tuer_endschalter(&tuer, TUER_ENDSCHALTER_OFFEN), TUER_OK);
    EXPECT_EQ(tuer.zustand, TUER_OFFEN);
    EXPECT_EQ(motor(), TUER_MOTOR_STOPP);
}

// ---------------------------------------------------------------- Grenzwerte
struct Grenzwert { int32_t wert; bool zulaessig; };
void PrintTo(const Grenzwert &g, std::ostream *os) { *os << g.wert << (g.zulaessig ? " zulaessig" : " unzulaessig"); }

class REQ03_Offenhaltezeit : public ::testing::TestWithParam<Grenzwert> {};
TEST_P(REQ03_Offenhaltezeit, GrenzenEingeschlossen) {
    Hardware hw;
    tuer_t tuer{};
    const tuer_hal_t hal = hw.hal();
    const tuer_konfiguration_t k{static_cast<uint32_t>(GetParam().wert), LAUFZEIT_MAX};
    EXPECT_EQ(tuer_init(&tuer, &hal, &k), GetParam().zulaessig ? TUER_OK : TUER_FEHLER_BEREICH);
}
INSTANTIATE_TEST_SUITE_P(Grenzen, REQ03_Offenhaltezeit,
    ::testing::Values(Grenzwert{0, false}, Grenzwert{999, false}, Grenzwert{1000, true}, Grenzwert{1001, true},
                      Grenzwert{59999, true}, Grenzwert{60000, true}, Grenzwert{60001, false}));

class REQ10_Temperatur : public Tuer, public ::testing::WithParamInterface<Grenzwert> {};
TEST_P(REQ10_Temperatur, GrenzenEingeschlossen) {
    tuer_temperatur(&tuer, static_cast<int16_t>(GetParam().wert));
    EXPECT_EQ(tuer.stoerung, GetParam().zulaessig ? TUER_KEINE_STOERUNG : TUER_STOERUNG_TEMPERATUR);
}
INSTANTIATE_TEST_SUITE_P(Grenzen, REQ10_Temperatur,
    ::testing::Values(Grenzwert{-201, false}, Grenzwert{-200, true}, Grenzwert{-199, true},
                      Grenzwert{499, true}, Grenzwert{500, true}, Grenzwert{501, false}));

// ---------------------------------------------------------------- Zyklus
TEST_F(Tuer, REQ04_SchliesstErstNachDerOffenhaltezeit) {
    bringeAuf();
    warte(OFFENHALTEZEIT - 1);
    EXPECT_EQ(tuer.zustand, TUER_OFFEN);
    warte(1);
    EXPECT_EQ(tuer.zustand, TUER_SCHLIESST);
    EXPECT_EQ(motor(), TUER_MOTOR_ZU);
}

TEST_F(Tuer, REQ04_VollstaendigerZyklusWirdGezaehlt) {
    for (uint32_t zyklus = 1; zyklus <= 3; ++zyklus) {
        bringeZumSchliessen();
        EXPECT_EQ(tuer_endschalter(&tuer, TUER_ENDSCHALTER_GESCHLOSSEN), TUER_OK);
        EXPECT_EQ(tuer.zustand, TUER_GESCHLOSSEN);
        EXPECT_EQ(motor(), TUER_MOTOR_STOPP);
        EXPECT_EQ(tuer.zyklen, zyklus);
    }
}

TEST_F(Tuer, REQ04_PrellenderEndschalterZaehltNichtDoppelt) {
    bringeZumSchliessen();
    tuer_endschalter(&tuer, TUER_ENDSCHALTER_GESCHLOSSEN);
    EXPECT_EQ(tuer_endschalter(&tuer, TUER_ENDSCHALTER_GESCHLOSSEN), TUER_ABGELEHNT);
    EXPECT_EQ(tuer.zyklen, 1u);
}

TEST_F(Tuer, REQ05_BewegungBeimSchliessenOeffnetWieder) {
    bringeZumSchliessen();
    tuer_bewegung(&tuer);
    EXPECT_EQ(tuer.zustand, TUER_OEFFNET);
    EXPECT_EQ(motor(), TUER_MOTOR_AUF);
    EXPECT_EQ(tuer.zyklen, 0u);
}

TEST_F(Tuer, REQ05_BewegungBeiOffenerTuerStartetZeitNeu) {
    bringeAuf();
    warte(OFFENHALTEZEIT - 1);
    tuer_bewegung(&tuer);
    warte(OFFENHALTEZEIT - 1);
    EXPECT_EQ(tuer.zustand, TUER_OFFEN);
    warte(1);
    EXPECT_EQ(tuer.zustand, TUER_SCHLIESST);
}

// ---------------------------------------------------------------- Lichtschranke
TEST_F(Tuer, REQ06_HindernisBeimSchliessenOeffnetWieder) {
    bringeZumSchliessen();
    tuer_lichtschranke(&tuer, true);
    EXPECT_EQ(tuer.zustand, TUER_OEFFNET);
    EXPECT_EQ(motor(), TUER_MOTOR_AUF);
}

TEST_F(Tuer, REQ06_BelegteLichtschrankeHaeltDieTuerOffen) {
    bringeAuf();
    tuer_lichtschranke(&tuer, true);
    warte(10 * OFFENHALTEZEIT);
    EXPECT_EQ(tuer.zustand, TUER_OFFEN);

    tuer_lichtschranke(&tuer, false);
    warte(OFFENHALTEZEIT - 1);
    EXPECT_EQ(tuer.zustand, TUER_OFFEN);
    warte(1);
    EXPECT_EQ(tuer.zustand, TUER_SCHLIESST);
}

TEST_F(Tuer, REQ06_WiederholtesFreiMeldenVerlaengertDieZeitNicht) {
    bringeAuf();
    warte(OFFENHALTEZEIT - 1);
    tuer_lichtschranke(&tuer, false);
    warte(1);
    EXPECT_EQ(tuer.zustand, TUER_SCHLIESST);
}

TEST_F(Tuer, REQ07_ErstDasDritteHindernisFuehrtZurStoerung) {
    hindernis();
    hindernis();
    EXPECT_EQ(tuer.stoerung, TUER_KEINE_STOERUNG);
    hindernis();
    EXPECT_EQ(tuer.zustand, TUER_STOERUNG);
    EXPECT_EQ(tuer.stoerung, TUER_STOERUNG_HINDERNIS);
}

TEST_F(Tuer, REQ07_VollstaendigesSchliessenSetztZaehlungZurueck) {
    for (int zyklus = 0; zyklus < 4; ++zyklus) {
        hindernis();
        bringeZumSchliessen();
        tuer_endschalter(&tuer, TUER_ENDSCHALTER_GESCHLOSSEN);
        ASSERT_EQ(tuer.zustand, TUER_GESCHLOSSEN) << "Zyklus " << zyklus;
    }
}

// ---------------------------------------------------------------- Nachtbetrieb
TEST_F(Tuer, REQ08_NachtsOeffnetNurDerBadge) {
    ASSERT_EQ(tuer_betriebsart(&tuer, TUER_NACHT), TUER_OK);
    EXPECT_EQ(tuer_bewegung(&tuer), TUER_ABGELEHNT);
    EXPECT_EQ(tuer.zustand, TUER_GESCHLOSSEN);
    EXPECT_EQ(tuer_badge(&tuer), TUER_OK);
    EXPECT_EQ(tuer.zustand, TUER_OEFFNET);
}

// ---------------------------------------------------------------- Laufzeitüberwachung
TEST_F(Tuer, REQ09_BlockierterMotorBeimOeffnenWirdGestoppt) {
    tuer_badge(&tuer);
    warte(LAUFZEIT_MAX);
    EXPECT_EQ(tuer.zustand, TUER_OEFFNET);
    warte(1);
    EXPECT_EQ(tuer.stoerung, TUER_STOERUNG_MOTOR);
    EXPECT_EQ(motor(), TUER_MOTOR_STOPP);
}

TEST_F(Tuer, REQ09_BlockierterMotorBeimSchliessenWirdGestoppt) {
    bringeZumSchliessen();
    warte(LAUFZEIT_MAX + 1);
    EXPECT_EQ(tuer.stoerung, TUER_STOERUNG_MOTOR);
    EXPECT_EQ(motor(), TUER_MOTOR_STOPP);
}

TEST_F(Tuer, REQ09_BlockierterMotorAufDemFluchtwegWirdGestoppt) {
    tuer_temperatur(&tuer, 600);
    ASSERT_EQ(motor(), TUER_MOTOR_AUF);
    warte(LAUFZEIT_MAX + 1);
    EXPECT_EQ(tuer.stoerung, TUER_STOERUNG_MOTOR);
    EXPECT_EQ(motor(), TUER_MOTOR_STOPP);
}

// ---------------------------------------------------------------- Störung
TEST_F(Tuer, REQ11_TemperaturstoerungOeffnetDenFluchtweg) {
    tuer_temperatur(&tuer, 600);
    EXPECT_EQ(motor(), TUER_MOTOR_AUF);
    EXPECT_EQ(tuer_endschalter(&tuer, TUER_ENDSCHALTER_OFFEN), TUER_OK);
    EXPECT_EQ(motor(), TUER_MOTOR_STOPP);
    EXPECT_EQ(tuer_endschalter(&tuer, TUER_ENDSCHALTER_OFFEN), TUER_ABGELEHNT) << "Prellen";
    warte(10 * OFFENHALTEZEIT);
    EXPECT_EQ(tuer.zustand, TUER_STOERUNG) << "Die Tür darf in der Störung nicht schliessen";
}

TEST_F(Tuer, REQ11_StoerungBeiOffenerTuerBewegtDenMotorNicht) {
    bringeAuf();
    const auto vorher = hw.befehle;
    tuer_temperatur(&tuer, 600);
    EXPECT_EQ(hw.befehle, vorher);
}

TEST_F(Tuer, REQ11_BewegungUndBadgeBleibenOhneWirkung) {
    tuer_temperatur(&tuer, 600);
    EXPECT_EQ(tuer_bewegung(&tuer), TUER_ABGELEHNT);
    EXPECT_EQ(tuer_badge(&tuer), TUER_ABGELEHNT);
    EXPECT_EQ(tuer.zustand, TUER_STOERUNG);
}

TEST_F(Tuer, REQ11_QuittierenErstWennDieTemperaturStimmt) {
    tuer_temperatur(&tuer, 600);
    tuer_endschalter(&tuer, TUER_ENDSCHALTER_OFFEN);
    EXPECT_EQ(tuer_quittieren(&tuer), TUER_ABGELEHNT);
    tuer_temperatur(&tuer, 500);
    EXPECT_EQ(tuer_quittieren(&tuer), TUER_OK);
    EXPECT_EQ(tuer.zustand, TUER_OFFEN);
    EXPECT_EQ(tuer.stoerung, TUER_KEINE_STOERUNG);
    warte(OFFENHALTEZEIT);
    EXPECT_EQ(tuer.zustand, TUER_SCHLIESST);
}

TEST_F(Tuer, REQ11_QuittierenErstWennDieLichtschrankeFreiIst) {
    hindernis();
    hindernis();
    bringeZumSchliessen();
    tuer_lichtschranke(&tuer, true);
    ASSERT_EQ(tuer.stoerung, TUER_STOERUNG_HINDERNIS);
    EXPECT_EQ(tuer_quittieren(&tuer), TUER_ABGELEHNT);
    tuer_lichtschranke(&tuer, false);
    EXPECT_EQ(tuer_quittieren(&tuer), TUER_OK);
    EXPECT_EQ(tuer.zustand, TUER_OEFFNET) << "Die Tür war noch nicht ganz offen";

    // Nach dem Quittieren beginnt die Zählung von vorn.
    tuer_endschalter(&tuer, TUER_ENDSCHALTER_OFFEN);
    hindernis();
    EXPECT_EQ(tuer.stoerung, TUER_KEINE_STOERUNG);
}

TEST_F(Tuer, REQ11_ErsteStoerungBleibtSichtbar) {
    hindernis();
    hindernis();
    hindernis();
    tuer_temperatur(&tuer, 600);
    EXPECT_EQ(tuer.stoerung, TUER_STOERUNG_HINDERNIS);
}

TEST_F(Tuer, REQ11_OhneStoerungGibtEsNichtsZuQuittieren) {
    EXPECT_EQ(tuer_quittieren(&tuer), TUER_ABGELEHNT);
    EXPECT_EQ(tuer.zustand, TUER_GESCHLOSSEN);
}

// ---------------------------------------------------------------- Überlauf des Zeitzählers
TEST_F(Tuer, REQ12_OffenhaltezeitUeberDenUeberlaufHinweg) {
    starte(UINT32_MAX - 1000);
    bringeAuf();
    warte(OFFENHALTEZEIT - 1);
    ASSERT_LT(hw.zeit, OFFENHALTEZEIT) << "Der Zähler muss übergelaufen sein";
    EXPECT_EQ(tuer.zustand, TUER_OFFEN);
    warte(1);
    EXPECT_EQ(tuer.zustand, TUER_SCHLIESST);
}

TEST_F(Tuer, REQ12_LaufzeitueberwachungUeberDenUeberlaufHinweg) {
    starte(UINT32_MAX - 1000);
    tuer_badge(&tuer);
    warte(LAUFZEIT_MAX);
    EXPECT_EQ(tuer.zustand, TUER_OEFFNET);
    warte(1);
    EXPECT_EQ(tuer.stoerung, TUER_STOERUNG_MOTOR);
}

// ---------------------------------------------------------------- Ungültige Aufrufe
TEST_F(Tuer, REQ13_NullzeigerLiefernEinenFehlercode) {
    EXPECT_EQ(tuer_schritt(nullptr), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_bewegung(nullptr), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_badge(nullptr), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_lichtschranke(nullptr, true), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_endschalter(nullptr, TUER_ENDSCHALTER_OFFEN), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_temperatur(nullptr, 200), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_betriebsart(nullptr, TUER_NACHT), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_quittieren(nullptr), TUER_FEHLER_PARAMETER);
}

TEST_F(Tuer, REQ13_UnvollstaendigeInitialisierungWirdAbgelehnt) {
    const tuer_hal_t hal = hw.hal();
    const tuer_konfiguration_t k{OFFENHALTEZEIT, LAUFZEIT_MAX};
    tuer_hal_t ohneUhr = hal, ohneMotor = hal;
    ohneUhr.zeit_ms = nullptr;
    ohneMotor.motor = nullptr;
    const tuer_konfiguration_t ohneLaufzeit{OFFENHALTEZEIT, 0};

    EXPECT_EQ(tuer_init(nullptr, &hal, &k), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_init(&tuer, nullptr, &k), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_init(&tuer, &hal, nullptr), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_init(&tuer, &ohneUhr, &k), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_init(&tuer, &ohneMotor, &k), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer_init(&tuer, &hal, &ohneLaufzeit), TUER_FEHLER_BEREICH);
}

TEST_F(Tuer, REQ13_UnbekannteBetriebsartAendertNichts) {
    tuer_betriebsart(&tuer, TUER_NACHT);
    EXPECT_EQ(tuer_betriebsart(&tuer, static_cast<tuer_betriebsart_t>(2)), TUER_FEHLER_PARAMETER);
    EXPECT_EQ(tuer.betriebsart, TUER_NACHT);
}

}  // namespace
