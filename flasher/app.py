from __future__ import annotations
import argparse
import json
from pathlib import Path
import sys

# PyInstaller executes this file as a script; keep imports stable in both modes.
if not getattr(sys, "frozen", False):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from flasher.core import BOARD, install, load_bundle


def resource_root():
    return Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parents[1]))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--report")
    parser.add_argument("--screenshot")
    args = parser.parse_args()
    root = resource_root()
    if args.self_test:
        import esptool
        from PySide6 import QtCore, QtWidgets
        esptool.main(["version"])
        from serial.tools import list_ports
        result = {"bundles": {c: load_bundle(root, c)["version"] for c in ("stable",)},
                  "esptool": esptool.__version__, "qt": QtCore.qVersion(), "serial_opened": False}
        if args.report:
            Path(args.report).write_text(json.dumps(result, indent=2), encoding="utf-8")
        if sys.stdout is not None:
            print(json.dumps(result))
        return 0

    from PySide6.QtCore import QThread, Signal
    from PySide6.QtGui import QFont
    from PySide6.QtWidgets import (QApplication, QComboBox, QHBoxLayout, QLabel, QMainWindow,
                                  QMessageBox, QPushButton, QPlainTextEdit, QVBoxLayout, QWidget)
    from serial.tools import list_ports

    class Installer(QThread):
        output = Signal(str)
        outcome = Signal(bool, str)

        def __init__(self, channel, port, parent):
            super().__init__(parent)
            self.channel, self.port = channel, port

        def run(self):
            try:
                install(root, self.channel, self.port, erase_confirmed=True, emit=self.output.emit)
                self.outcome.emit(True, "Fertig. Der Wecker startet jetzt neu.")
            except BaseException as error:
                if isinstance(error, SystemExit) and error.code in (0, None):
                    # No success is inferred from an early library exit.
                    message = "Installation vorzeitig beendet. Bitte Protokoll pruefen."
                else:
                    message = str(error) or type(error).__name__
                self.outcome.emit(False, message)

    class Window(QMainWindow):
        def __init__(self):
            super().__init__()
            self.worker = None
            self.setWindowTitle("GerNetiX · Axolotl-Wecker installieren")
            self.resize(690, 650)
            outer = QWidget()
            self.setCentralWidget(outer)
            layout = QVBoxLayout(outer)
            layout.setContentsMargins(26, 22, 26, 22)
            layout.setSpacing(14)
            title = QLabel("Axolotl-Wecker")
            title.setFont(QFont("", 22, QFont.Weight.DemiBold))
            layout.addWidget(title)
            subtitle = QLabel("Firmware installieren · Windows & Mac · offline")
            layout.addWidget(subtitle)
            board = QLabel(BOARD)
            board.setWordWrap(True)
            layout.addWidget(board)
            self.channel = QComboBox()
            self.channel.addItem("Axolotl 1.0.0 · 2,8 Zoll · PCA9685", "stable")
            layout.addWidget(self.channel)
            row = QHBoxLayout()
            self.ports = QComboBox()
            self.ports.setMinimumWidth(410)
            self.refresh = QPushButton("USB suchen")
            self.refresh.clicked.connect(self.scan)
            row.addWidget(self.ports, 1)
            row.addWidget(self.refresh)
            layout.addLayout(row)
            note = QLabel("Nur dieses Board per USB-Datenkabel anschliessen.\n"
                          "Die Neuinstallation loescht vorhandene WLAN-Einstellungen und Weckzeiten.\n"
                          "Danach WLAN direkt auf dem Touchdisplay einrichten.")
            note.setWordWrap(True)
            note.setStyleSheet("background:#fff4d8; color:#43341d; padding:12px; border-radius:8px;")
            layout.addWidget(note)
            self.start = QPushButton("Firmware installieren …")
            self.start.setMinimumHeight(44)
            self.start.clicked.connect(self.confirm)
            layout.addWidget(self.start)
            self.status = QLabel("Bereit. Es wird erst nach deiner Bestaetigung geschrieben.")
            self.status.setWordWrap(True)
            layout.addWidget(self.status)
            self.log = QPlainTextEdit()
            self.log.setReadOnly(True)
            self.log.setPlaceholderText("Der Ablauf erscheint hier. Es werden keine Aufnahmen oder WLAN-Passwoerter abgefragt.")
            layout.addWidget(self.log, 1)
            help_label = QLabel("Board wird nicht gefunden? BOOT gedrueckt halten, RESET kurz druecken,\n"
                                "BOOT loslassen und erneut USB suchen. Falls RESET fehlt: beim\n"
                                "USB-Einstecken BOOT halten. Andere serielle Programme schliessen.")
            help_label.setWordWrap(True)
            layout.addWidget(help_label)
            self.setStyleSheet("QMainWindow{background:#f3f6fa} QLabel{color:#172b44} "
                               "QComboBox,QPlainTextEdit{padding:8px;background:white;color:#172b44;border:1px solid #c9d4df;border-radius:6px} "
                               "QPushButton{padding:9px 14px;background:#1a567b;color:white;border:0;border-radius:6px} "
                               "QPushButton:disabled{background:#a0aab6}")
            try:
                for channel in ("stable",):
                    load_bundle(root, channel)
            except Exception as error:
                self.status.setText(str(error))
                self.start.setEnabled(False)
            self.scan()

        def scan(self):
            previous = self.ports.currentData()
            self.ports.clear()
            for port in list_ports.comports():
                if port.vid is not None:
                    self.ports.addItem(f"{port.device} · {port.description}", port.device)
            if self.ports.count() == 0:
                self.ports.addItem("Noch kein USB-Board gefunden", None)
            index = self.ports.findData(previous)
            if index >= 0:
                self.ports.setCurrentIndex(index)

        def confirm(self):
            port = self.ports.currentData()
            if not port:
                QMessageBox.information(self, "USB-Verbindung fehlt", "Bitte das Board anschliessen und USB suchen.")
                return
            channel = self.channel.currentData()
            answer = QMessageBox.question(self, "Neuinstallation bestaetigen",
                f"Ist an {port} dein ES3C28P angeschlossen?\n\nVorhandene Firmware, WLAN-Einstellungen und Weckzeiten werden geloescht."
                "\n\nJetzt installieren?", QMessageBox.StandardButton.Yes | QMessageBox.StandardButton.No,
                QMessageBox.StandardButton.No)
            if answer != QMessageBox.StandardButton.Yes:
                return
            self.log.clear()
            for control in (self.start, self.refresh, self.channel, self.ports):
                control.setEnabled(False)
            self.status.setText("Board und Dateien werden geprueft. USB bitte angeschlossen lassen.")
            self.worker = Installer(channel, port, self)
            self.worker.output.connect(self.append_output)
            self.worker.outcome.connect(self.done)
            self.worker.finished.connect(self.finished)
            self.worker.start()

        def append_output(self, text):
            from PySide6.QtGui import QTextCursor
            self.log.moveCursor(QTextCursor.MoveOperation.End)
            self.log.insertPlainText(text)
            self.log.ensureCursorVisible()

        def done(self, success, message):
            self.status.setText(message if success else "Installation nicht abgeschlossen: " + message)

        def finished(self):
            for control in (self.start, self.refresh, self.channel, self.ports):
                control.setEnabled(True)

        def closeEvent(self, event):
            if self.worker and self.worker.isRunning():
                QMessageBox.information(self, "Installation laeuft", "Bitte bis zum Abschluss warten und das USB-Kabel nicht trennen.")
                event.ignore()
            else:
                event.accept()

    app = QApplication(sys.argv[:1])
    window = Window()
    window.show()
    if args.screenshot:
        app.processEvents()
        if not window.grab().save(args.screenshot):
            raise RuntimeError("Screenshot konnte nicht gespeichert werden.")
        window.close()
        return 0
    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
