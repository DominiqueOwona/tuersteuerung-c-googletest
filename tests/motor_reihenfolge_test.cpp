// REQ-14: Reihenfolge der Motorbefehle, geprüft mit GoogleMock.
#include <gmock/gmock.h>

#include "tuer.h"

namespace {

using ::testing::InSequence;
using ::testing::StrictMock;

struct MotorMock {
    uint32_t zeit = 0;
    MOCK_METHOD(void, motor, (tuer_motor_t befehl));
};

tuer_hal_t hal(MotorMock &m) {
    return {&m,
            [](void *k) { return static_cast<MotorMock *>(k)->zeit; },
            [](void *k, tuer_motor_t b) { static_cast<MotorMock *>(k)->motor(b); }};
}

// StrictMock: Jeder nicht erwartete Motorbefehl lässt den Test scheitern.
TEST(MotorReihenfolge, REQ14_StoppVorJedemRichtungswechsel) {
    StrictMock<MotorMock> m;
    const tuer_hal_t h = hal(m);
    const tuer_konfiguration_t k{5000, 4000};
    tuer_t tuer{};
    {
        InSequence reihenfolge;
        EXPECT_CALL(m, motor(TUER_MOTOR_STOPP));  // Initialisierung
        EXPECT_CALL(m, motor(TUER_MOTOR_AUF));    // Bewegung
        EXPECT_CALL(m, motor(TUER_MOTOR_STOPP));  // Endschalter offen
        EXPECT_CALL(m, motor(TUER_MOTOR_ZU));     // Offenhaltezeit abgelaufen
        EXPECT_CALL(m, motor(TUER_MOTOR_STOPP));  // Hindernis: zuerst anhalten
        EXPECT_CALL(m, motor(TUER_MOTOR_AUF));    // dann öffnen
    }
    ASSERT_EQ(tuer_init(&tuer, &h, &k), TUER_OK);
    tuer_bewegung(&tuer);
    tuer_endschalter(&tuer, TUER_ENDSCHALTER_OFFEN);
    m.zeit += 5000;
    tuer_schritt(&tuer);
    tuer_lichtschranke(&tuer, true);
}

TEST(MotorReihenfolge, REQ14_KeineWiederholtenBefehle) {
    StrictMock<MotorMock> m;
    const tuer_hal_t h = hal(m);
    const tuer_konfiguration_t k{5000, 4000};
    tuer_t tuer{};
    EXPECT_CALL(m, motor(TUER_MOTOR_STOPP)).Times(1);
    EXPECT_CALL(m, motor(TUER_MOTOR_AUF)).Times(1);

    ASSERT_EQ(tuer_init(&tuer, &h, &k), TUER_OK);
    for (int i = 0; i < 5; ++i) {
        tuer_bewegung(&tuer);
        tuer_schritt(&tuer);
    }
}

}  // namespace
