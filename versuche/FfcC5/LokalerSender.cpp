// Bindungsversuch mit der öffentlichen TuyaOS-Schnittstelle für lokale
// FFC-Fernbedienungen. Aufruf nur nach Initialisierung der Plattform.
// Keine automatische Kopplung beim Start und keine Test-Nutzdaten.
#include <cstddef>
#include <ffc_app.h>

namespace LscFfc {
int koppeln(ffc_status_cb &zustand, ffc_recv_cb &empfang) {
    if (!zustand || !empfang) return -1;
    int fehler = tuya_iot_wifi_ffc_init(FFC_MASTER, &zustand, &empfang);
    if (fehler != 0) return fehler;
    int modus = FFC_MASTER_TYPE_LOCAL;
    fehler = tuya_iot_wifi_ffc_control(FFC_MASTER_TYPE_SET_FLAG, &modus);
    if (fehler != 0) return fehler;
    fehler = tuya_iot_wifi_ffc_control(FFC_CHANNEL_SCAN_FLAG, nullptr);
    if (fehler != 0) return fehler;
    return tuya_iot_wifi_ffc_bind(30);
}
} // namespace LscFfc
