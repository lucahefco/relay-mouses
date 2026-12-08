"""Relay capture-free application. No vision/capture/model imports."""
import os
import sys
import time
from pathlib import Path

from PySide6.QtCore import QTimer, QLockFile, QSignalBlocker
from PySide6.QtGui import QKeySequence, QShortcut
from PySide6.QtWidgets import (QApplication, QMainWindow, QWidget, QVBoxLayout,
    QHBoxLayout, QLabel, QPushButton, QComboBox, QMessageBox, QGroupBox)

from .core.relay_profiles import command
from .brand import APP_VERSION
from .services.port_discovery import candidates
from .services.raw_mouse import RawMouseReader
from .services.relay_transport import RelayTransport
from .ui.theme import build_style


class RelayWindow(QMainWindow):
    def __init__(self, capture=True):
        super().__init__()
        self.setWindowTitle(f'Relay {APP_VERSION} — mouse bridge')
        self.resize(760,570)
        self.transport=RelayTransport()
        self.reader=RawMouseReader()
        self.devices=set()
        self.sequence=0
        self.pending_command=None
        self.status_buffer=bytearray()
        self.last_status={}
        self.catalog={}
        self.catalog_requested=False
        self.catalog_deadline=0.0
        self.catalog_received=set()
        self.capture=capture
        self._registered=False
        root=QWidget(); self.setCentralWidget(root)
        layout=QVBoxLayout(root); layout.setContentsMargins(28,24,28,24); layout.setSpacing(16)
        title=QLabel('RELAY'); title.setStyleSheet('font-size:28px;font-weight:700')
        layout.addWidget(title)
        layout.addWidget(QLabel('Your mouse. Your profiles. One direct connection.'))
        group=QGroupBox('Laptop → serial adapter → Relay Mouse → PC'); grid=QVBoxLayout(group)
        row=QHBoxLayout(); self.ports=QComboBox(); self.refresh=QPushButton('Refresh adapters')
        self.connect_button=QPushButton('Connect')
        row.addWidget(self.ports,1); row.addWidget(self.refresh); row.addWidget(self.connect_button); grid.addLayout(row)
        self.link_status=QLabel('Disconnected'); grid.addWidget(self.link_status)
        layout.addWidget(group)
        group=QGroupBox('Physical mouse'); grid=QVBoxLayout(group)
        self.mice=QComboBox(); self.mice.addItem('Move your mouse, then select it here',None)
        grid.addWidget(self.mice)
        grid.addWidget(QLabel('Only the selected device is forwarded. Laptop cursor control stays available.'))
        self.bridge=QPushButton('Start bridge  ·  F8'); grid.addWidget(self.bridge)
        self.bridge_status=QLabel('Paused — no mouse input forwarded'); grid.addWidget(self.bridge_status)
        self.queue_status=QLabel('Queue delay measures laptop waiting time, not end-to-end HID latency.')
        self.queue_status.setWordWrap(True); grid.addWidget(self.queue_status)
        layout.addWidget(group)
        group=QGroupBox('Profiles stored on your Relay Mouse'); row=QHBoxLayout(group)
        self.profiles=QComboBox()
        self.profiles.addItem('Waiting for firmware profile list',None)
        self.activate=QPushButton('Use profile'); self.engine=QPushButton('Toggle engine  ·  F9')
        row.addWidget(self.profiles,1); row.addWidget(self.activate); row.addWidget(self.engine)
        layout.addWidget(group)
        self.profile_status=QLabel('Stored profiles are preserved; no automatic overwrite.'); layout.addWidget(self.profile_status)
        self.error=QLabel(''); self.error.setWordWrap(True); self.error.setStyleSheet('color:#FFB7A5'); layout.addWidget(self.error)
        footer=QLabel('F8 pause/start · F9 engine · F10 next profile (while this window is focused)')
        footer.setWordWrap(True); layout.addWidget(footer); layout.addStretch()
        self.refresh.clicked.connect(self.refresh_ports)
        self.connect_button.clicked.connect(self.connect_port)
        self.bridge.clicked.connect(self.toggle_bridge)
        self.activate.clicked.connect(lambda:self.profile_command(3,self.profiles.currentData()))
        self.engine.clicked.connect(lambda:self.profile_command(2))
        self.mice.currentIndexChanged.connect(self.pause)
        self.reader.signals.report.connect(self.mouse_report)
        self.reader.signals.error.connect(self.capture_error)
        self.reader.signals.removed.connect(self.mouse_removed)
        self.shortcuts=[]
        for key,callback in [('F8',self.toggle_bridge),('F9',lambda:self.profile_command(2)),('F10',self.next_profile)]:
            shortcut=QShortcut(QKeySequence(key),self); shortcut.activated.connect(callback); self.shortcuts.append(shortcut)
        self.timer=QTimer(self); self.timer.timeout.connect(self.update_status); self.timer.start(100)
        self.refresh_ports()

    def showEvent(self,event):
        super().showEvent(event)
        if self.capture and not self._registered:
            try:
                self.reader.register(int(self.winId()))
                QApplication.instance().installNativeEventFilter(self.reader)
                self._registered=True
            except Exception as error: self.capture_error(str(error))

    def refresh_ports(self):
        previous=self.ports.currentData(); self.ports.clear()
        try:
            for adapter in candidates():
                self.ports.addItem(f'{adapter.port} — {adapter.description}',adapter.port)
            if previous:
                index=self.ports.findData(previous)
                if index>=0:self.ports.setCurrentIndex(index)
            if not self.ports.count(): self.ports.addItem('No CP2102 detected',None)
        except Exception as error: self.error.setText(str(error))

    def connect_port(self):
        try:
            if self.transport.connected:
                self.transport.close()
            else:
                port=self.ports.currentData()
                if not port: raise RuntimeError('Connect the CP2102 adapter to this laptop, then refresh')
                self.transport.connect(port)
                self.status_buffer.clear(); self.last_status={}; self.pending_command=None
                self.catalog={}; self.catalog_received=set(); self.catalog_requested=False
                self.profiles.clear(); self.profiles.addItem('Waiting for firmware profile list',None)
        except Exception as error:self.error.setText(str(error))

    def pause(self,*_):
        self.transport.disarm()

    def toggle_bridge(self):
        try:
            if self.transport.armed or self.transport.starting:self.pause()
            else:
                if self.mice.currentData() is None:raise RuntimeError('Move and select your physical mouse first')
                if not self._registered:raise RuntimeError('Raw mouse capture is unavailable')
                self.transport.arm()
        except Exception as error:self.error.setText(str(error))

    def mouse_report(self,report):
        device,dx,dy,wheel,buttons=report
        if device not in self.devices:
            self.devices.add(device)
            self.mice.addItem(self.reader.device_name(device),device)
        if device==self.mice.currentData():
            try:self.transport.mouse(dx,dy,wheel,buttons)
            except Exception as error:self.capture_error(str(error))

    def capture_error(self,error):
        self.pause(); self.error.setText('Mouse capture: '+error)

    def mouse_removed(self,device):
        if self.mice.currentData()==device:
            self.pause(); self.error.setText('Selected mouse disconnected; bridge paused')
        index=self.mice.findData(device)
        if index>=0:self.mice.removeItem(index)
        self.devices.discard(device)

    def profile_command(self,action,slot=0):
        if action==3 and slot not in self.catalog:
            self.error.setText('Select an occupied profile confirmed by the firmware'); return
        if not self.transport.ready or time.monotonic()-self.transport.last_feedback>5:
            self.error.setText('Wait for fresh Relay firmware feedback'); return
        if self.pending_command:
            self.error.setText('Waiting for the previous profile command acknowledgement'); return
        self.sequence=(self.sequence+1)&0xFFFF
        if self.transport.send_raw(command(self.sequence,action,slot)):
            self.pending_command=(self.sequence,time.monotonic(),action)

    def next_profile(self):
        self.profile_command(8)

    def _catalog_line(self,fields):
        if not self.catalog_requested: return
        if fields==['RCAT','END']:
            if len(self.catalog_received)!=48:
                self.error.setText('Incomplete firmware profile list; reconnect to retry'); return
            with QSignalBlocker(self.profiles):
                self.profiles.clear()
                for slot,(order,name) in sorted(self.catalog.items(),key=lambda item:(item[1][0],item[0])):
                    self.profiles.addItem(f'{slot+1:02d}  {name}',slot)
                self.profiles.setCurrentIndex(self.profiles.findData(self.last_status.get('slot')))
            self.catalog_deadline=0.0
            return
        if len(fields)!=5:return
        try:
            slot,occupied,order=map(int,fields[1:4])
            name=bytes.fromhex(fields[4]).decode('utf-8',errors='replace')
            if not 0<=slot<48 or occupied not in (0,1) or not 0<=order<=255:return
            self.catalog_received.add(slot)
            if occupied:self.catalog[slot]=(order,name or f'Profile {slot+1}')
            else:self.catalog.pop(slot,None)
        except ValueError:return

    def update_status(self):
        t=self.transport
        t.ui_heartbeat=time.monotonic()
        self.connect_button.setText('Disconnect' if t.connected else 'Connect')
        age=time.monotonic()-t.last_feedback if t.last_feedback else None
        self.link_status.setText('Relay firmware connected' if t.ready and age is not None and age<5 else ('Port open — waiting for Relay firmware' if t.connected else 'Disconnected'))
        self.bridge.setText('Pause bridge  ·  F8' if t.armed or t.starting else 'Start bridge  ·  F8')
        self.bridge_status.setText(f'Forwarding selected mouse · {t.sent} serial records sent' if t.armed else ('Starting — waiting for firmware acknowledgement' if t.starting else 'Paused — no mouse input forwarded'))
        self.queue_status.setText(f'Laptop queue peak: {t.max_queue_age_ms:.2f} ms · {t.max_queue_depth} records. Not end-to-end HID latency.')
        if t.error:self.error.setText(t.error)
        self.status_buffer.extend(t.read_available())
        while b'\n' in self.status_buffer:
            line,_,self.status_buffer=self.status_buffer.partition(b'\n')
            fields=line.decode('ascii',errors='replace').strip().split(',')
            if fields[0]=='RCAT':
                self._catalog_line(fields); continue
            if len(fields)<27 or fields[0]!='V105' or fields[24]!='RELAY1':continue
            try:
                ack=int(fields[1]); slot=int(fields[2]); enabled=bool(int(fields[3]))
                self.last_status={'ack':ack,'slot':slot,'enabled':enabled}
                self.profile_status.setText(f'Relay profile {slot+1} · engine {"ON" if enabled else "OFF"}')
                with QSignalBlocker(self.profiles):
                    self.profiles.setCurrentIndex(self.profiles.findData(slot))
                if self.pending_command and ack==self.pending_command[0]:
                    if len(fields)<34 or int(fields[33])!=1:
                        self.error.setText('Firmware rejected the profile command; active state unchanged')
                    self.pending_command=None
            except ValueError:continue
        if len(self.status_buffer)>4096:self.status_buffer.clear()
        if t.ready and t.session_ack_supported and not self.catalog_requested and not self.pending_command:
            self.profile_command(7)
            if self.pending_command:
                self.catalog_requested=True; self.catalog_deadline=time.monotonic()+3
        if self.catalog_deadline and time.monotonic()>self.catalog_deadline:
            self.catalog_deadline=0.0
            self.error.setText('Firmware profile list timed out; reconnect to retry')
        self.activate.setEnabled(bool(self.catalog) and not self.pending_command and not self.catalog_deadline)
        if self.pending_command and time.monotonic()-self.pending_command[1]>5:
            self.pending_command=None;self.error.setText('Profile command was not acknowledged; check connection before retrying')

    def closeEvent(self,event):
        self.timer.stop()
        self.transport.close()
        if self._registered:
            QApplication.instance().removeNativeEventFilter(self.reader)
            self.reader.close();self._registered=False
        event.accept()


def main():
    app=QApplication(sys.argv)
    app.setApplicationName('Relay')
    folder=Path(os.getenv('LOCALAPPDATA',str(Path.home())))/'Relay'
    folder.mkdir(parents=True,exist_ok=True)
    lock=QLockFile(str(folder/'app.lock'))
    if not lock.tryLock(0):return 0
    app.setStyleSheet(build_style('Midnight Glass','#AEB7C6',False))
    window=RelayWindow();window.show()
    return app.exec()


if __name__=='__main__':raise SystemExit(main())

