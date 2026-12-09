# Komponenten und Lizenzhinweise

## Flash-Tool

- **esptool 5.7.0** · Espressif Systems · GPL-2.0-or-later · [Quellcode](https://github.com/espressif/esptool/tree/v5.7.0). Das Flash-Tool steht entsprechend seiner GPL-kompatiblen Kombination unter GPL-3.0-or-later.
- **PySide6 / Qt 6.12.1** · The Qt Company und Beitragende · LGPL-3.0 bzw. weitere mitgelieferte Komponentenlizenzen · [Qt/PySide-Quellen](https://code.qt.io/cgit/pyside/pyside-setup.git/) · [Qt-Quellen](https://download.qt.io/official_releases/qt/6.12/). Die Qt-Bibliotheken werden dynamisch in einem Ordner-/App-Paket mitgeliefert. Sie können in der entpackten Anwendung ausgetauscht werden; keine Ein-Datei-Verschlüsselung oder Sperre zum Austausch wird eingesetzt.
- **pyserial 3.5** · Chris Liechti · BSD-3-Clause · [Quellcode](https://github.com/pyserial/pyserial/tree/v3.5).
- **Python** · Python Software Foundation · PSF-Lizenz · [Quellcode](https://www.python.org/downloads/source/).
- **PyInstaller** · GPL mit Bootloader-Ausnahme · [Quellcode und Lizenz](https://github.com/pyinstaller/pyinstaller). Es ist das Verpackungswerkzeug, kein Bestandteil der ESP32-Firmware.

Die beim App-Bau vorgefundenen Lizenzdateien der installierten Python-Abhängigkeiten werden zusätzlich im Paket unter `licenses/dependencies/` beigelegt. Anforderungen und festgelegte direkte Versionen stehen in `requirements*.txt`. Der vollständige Installer-Quellcode samt Bauanweisungen liegt in diesem Repository.

## Firmware

Die Firmware verwendet unter anderem **ESP-IDF 5.5.0** (Espressif, Apache-2.0 und komponentenabhängige Drittbedingungen) und **LovyanGFX 1.2.33** (Lovyan/Beitragende, FreeBSD-Lizenz und jeweilige Font-Lizenzen). Die unveränderten Hauptlizenztexte sind unter `licenses/firmware/` beigefügt. Firmware-Provenienz und Abnahmegrenzen stehen im README und im Firmware-Katalog.

