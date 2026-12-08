"""One owner for the CP2102 serial port; bounded queues and explicit arming."""
import queue
import threading
import time

from ..core.physical_input_protocol import PhysicalInput, SESSION_START, RELEASE, HEARTBEAT


class RelayTransport:
    def __init__(self):
        self.connected = False
        self.ready = False
        self.armed = False
        self.error = ''
        self._queue = queue.Queue(maxsize=256)
        self._rx = bytearray()
        self._lock = threading.RLock()
        self._stop = threading.Event()
        self._thread = None
        self._sequence = 0
        self._buttons = 0
        self._wheel_units = 0
        self.last_feedback = 0.0
        self.sent = 0
        self.max_queue_age_ms = 0.0
        self.max_queue_depth = 0
        self.ui_heartbeat = time.monotonic()

    def connect(self, port):
        self.close()
        import serial
        self._serial = serial.Serial(port=None,baudrate=921600,timeout=0,write_timeout=0.05,
                                     rtscts=False,dsrdtr=False,xonxoff=False)
        self._serial.dtr=False
        self._serial.rts=False
        self._serial.port=port
        self._serial.open()
        self._serial.reset_input_buffer()
        self._queue = queue.Queue(maxsize=256)
        self._rx.clear()
        self._sequence=0; self._buttons=0; self._wheel_units=0
        self.sent=0; self.max_queue_age_ms=0.0; self.max_queue_depth=0
        self.error=''; self.ready=False; self.last_feedback=0.0
        self._stop.clear(); self.connected=True
        self._thread=threading.Thread(target=self._run,name='relay-serial-owner',daemon=True)
        self._thread.start()

    def _packet(self,kind,dx=0,dy=0,wheel=0,buttons=0):
        record=PhysicalInput(self._sequence,dx,dy,wheel,buttons,kind).encode()
        self._sequence=(self._sequence+1)&0xFFFFFFFF
        return record

    def arm(self):
        with self._lock:
            if not self.connected or not self.ready or time.monotonic()-self.last_feedback>5:
                raise RuntimeError('Wait for fresh Relay firmware feedback before starting')
            if self.armed: return
            self._buttons=0; self._wheel_units=0
            if not self.send_raw(self._packet(SESSION_START)):
                raise RuntimeError('Unable to queue bridge start')
            self.ui_heartbeat=time.monotonic()
            self.armed=True

    def disarm(self):
        with self._lock:
            self.armed=False; self._buttons=0; self._wheel_units=0
            # No queued physical movement may replay after Pause.
            with self._queue.mutex:
                self._queue.queue.clear()
            if self.connected:
                self.send_raw(self._packet(RELEASE))

    def mouse(self,dx,dy,wheel_units,buttons):
        with self._lock:
            if not self.armed: return
            self._wheel_units+=wheel_units
            wheel=int(self._wheel_units/120)
            self._wheel_units-=wheel*120
            self._buttons=buttons
            self.send_raw(self._packet(1,dx,dy,wheel,buttons))

    def send_raw(self,data):
        if not self.connected or self._stop.is_set(): return False
        try:
            self._queue.put_nowait((time.monotonic(),bytes(data)))
            self.max_queue_depth=max(self.max_queue_depth,self._queue.qsize())
            return True
        except queue.Full:
            self.error='Input queue overloaded; bridge stopped. Reduce mouse polling rate.'
            self.armed=False; self._stop.set()
            return False

    def read_available(self):
        with self._lock:
            data=bytes(self._rx); self._rx.clear(); return data

    def _run(self):
        line_buffer=bytearray(); next_heartbeat=0.0
        try:
            while not self._stop.is_set():
                now=time.monotonic()
                incoming=self._serial.read(min(4096,self._serial.in_waiting))
                if incoming:
                    with self._lock:
                        self._rx.extend(incoming)
                        if len(self._rx)>65536: del self._rx[:-32768]
                    line_buffer.extend(incoming)
                    while b'\n' in line_buffer:
                        line,_,line_buffer=line_buffer.partition(b'\n')
                        fields=line.decode('ascii',errors='replace').strip().split(',')
                        if len(fields)>=27 and fields[0]=='V105' and fields[24]=='RELAY1':
                            try:
                                int(fields[25]); int(fields[26])
                            except ValueError: continue
                            self.ready=True; self.last_feedback=now
                    if len(line_buffer)>4096: line_buffer.clear()
                if self.armed and now-self.last_feedback>5:
                    self.error='Teensy feedback lost; bridge paused'; self.disarm()
                if self.armed and now-self.ui_heartbeat>0.35:
                    self.error='Mouse event loop stopped responding; bridge paused'; self.disarm()
                with self._lock:
                    if self.armed and now>=next_heartbeat:
                        self.send_raw(self._packet(HEARTBEAT,buttons=self._buttons))
                        next_heartbeat=now+0.02
                try: queued_at,data=self._queue.get(timeout=0.001)
                except queue.Empty: continue
                age=time.monotonic()-queued_at
                self.max_queue_age_ms=max(self.max_queue_age_ms,age*1000)
                if age>0.05:
                    raise RuntimeError('Serial output fell behind; stopped instead of replaying delayed input')
                if self._serial.write(data)!=len(data):
                    raise RuntimeError('Incomplete serial write')
                self.sent+=1
        except Exception as error:
            self.error=str(error)
        finally:
            with self._lock:
                self.armed=False; self.ready=False; self.connected=False
                release=self._packet(RELEASE)
            try:
                self._serial.write(release)
            except Exception: pass
            self._serial.close()

    def close(self):
        self._stop.set()
        if self._thread and self._thread is not threading.current_thread():
            self._thread.join(timeout=2)
            if self._thread.is_alive():
                raise RuntimeError('Serial worker has not stopped; refusing to open a second port owner')
        self._thread=None
        self.connected=False; self.ready=False; self.armed=False
