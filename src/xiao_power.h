/*
 * inkdash 2: Stromsparen auf dem Seeed XIAO nRF52840.
 */

#pragma once

// Den unbenutzten QSPI-Flash des XIAO (P25Q16H) in den Tiefschlaf schicken.
// Im Standby zieht er gut 10 µA (im Betrieb gemessen sogar ~55 µA mehr),
// im Tiefschlaf unter 1 µA. Er bleibt dort bis zum Befehl 0xAB oder bis die
// Spannung weg ist.
void flashDeepPowerDown();
