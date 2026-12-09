# Axolotl-Wecker

Firmware und USB-Flashprogramme für den Axolotl mit 2,8-Zoll-Touchscreen **ES3C28P, ESP32-S3, 16 MB Flash und 8 MB PSRAM**. Der Displaytitel lautet „Dein Wecker“. Die Uhr unterstützt vier Weckzeiten, Schlummern, Retro-Spiele und den optionalen Servoschwanz. Die Kiemensteuerung in Version 1.0.0 ist für die PWM-Platine PCA9685 mit bedrahteten RGB-LEDs implementiert. Für WS2812B/NeoPixel und das 3,5-Zoll-Board ES3C35P enthält dieses Release kein eigenes Profil.

## Installation über USB

1. [Aktuelles Release öffnen](https://github.com/GerNetiX/axolotl-wecker-firmware/releases/latest). Das ZIP für Windows x64, macOS arm64 (Apple-Chip) oder macOS x64 (Intel) herunterladen und vollständig entpacken. Auf dem Mac zeigt „Über diesen Mac“ den Chip an.
2. Das ES3C28P über ein **USB-Datenkabel direkt am Board** anschließen. Eine rückseitige reine Strombuchse überträgt keine Daten. Andere serielle Programme schließen.
3. Im entpackten Ordner unter Windows **Axolotl-Wecker-Flasher.exe**, auf dem Mac **Axolotl-Wecker-Flasher.app** öffnen. „USB suchen“ klicken und den Anschluss des Weckers auswählen.
4. „Firmware installieren …“ wählen. **Die bestätigte Neuinstallation löscht den gesamten Flash einschließlich WLAN-Daten, Weckzeiten und Kalibrierung.** Das USB-Kabel angeschlossen lassen, bis der Flasher den Abschluss meldet und das Board neu startet.
5. WLAN am Touchscreen einrichten und eine Weckzeit testen. Wird das Board nicht erkannt, BOOT halten, RESET kurz drücken, BOOT loslassen und „USB suchen“ erneut wählen.

Die nativen Programme arbeiten nach dem Download offline. Die Releases sind ohne kommerzielle Code-Signatur oder Apple-Notarisierung gebaut. Die Datei SHA256SUMS.txt im Release enthält die Prüfsummen der Downloads.

## Entwicklung

Unter firmware-source/ liegt der zusammengesetzte PlatformIO-Quellbaum. Der Build benötigt PlatformIO, Internet für den ersten Bezug der festgelegten Komponenten und das Profil es3c28p. Im Verzeichnis firmware-source/ mit `pio run -e es3c28p` kompilieren. Danach im Repository-Hauptverzeichnis mit `python3 tools/package_firmware.py` die vier Flashsegmente, das zusammengefügte Image und den SHA-256-Katalog für den Installer erzeugen. Das Buildsystem schreibt keine Daten auf ein Gerät.

Für die grafische Anwendung Python 3.12 mit virtueller Umgebung verwenden, `python -m pip install -r requirements-build.txt` und `python -m unittest discover -s tests -v` ausführen. `python -m flasher.app --self-test` prüft die Ressourcen ohne USB-Zugriff. `python tools/build_apps.py` erstellt auf dem jeweiligen Betriebssystem das native ZIP und startet den Selbsttest aus dem gebauten Programm.

Das Software-Release hat eine eigene Versionsnummer. V182 bezeichnet die Druck- und Bauunterlagen. Eine Prüfung am physischen Wecker ist für dieses Release noch offen.
