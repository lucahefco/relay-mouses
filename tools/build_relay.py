"""Compile the candidate and bind it to source/core/toolchain hashes."""
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'build_relay_descriptors'
PLATFORM=Path(os.environ['LOCALAPPDATA'])/'Arduino15/packages/teensy/hardware/avr/1.62.0'
FQBN='teensy:avr:teensy41:usb=genericmouse16,speed=600,opt=o2std,keys=en-us'

def hashes():
    result={}
    for path in sorted((ROOT/'firmware/TeensyHidProxy').rglob('*')):
        if path.is_file() and path.suffix in ('.ino','.h','.cpp','.c'):
            result[path.relative_to(ROOT).as_posix()]=hashlib.sha256(path.read_bytes()).hexdigest()
    return result

def core_hashes():
    paths=[PLATFORM/'boards.txt',PLATFORM/'platform.txt']
    paths+=sorted((PLATFORM/'cores/teensy4').rglob('*'))
    return {p.relative_to(PLATFORM).as_posix():hashlib.sha256(p.read_bytes()).hexdigest()
            for p in paths if p.is_file() and not p.name.endswith('.original')}

if __name__=='__main__':
    sources=hashes();core=core_hashes()
    cli=subprocess.check_output(['arduino-cli','version'],text=True).strip()
    subprocess.run(['arduino-cli','compile','--fqbn',FQBN,'--build-path',str(BUILD),
                    str(ROOT/'firmware/TeensyHidProxy')],check=True)
    if sources!=hashes() or core!=core_hashes():
        raise SystemExit('Source/core changed during build; rebuild required')
    artifacts={name:hashlib.sha256((BUILD/name).read_bytes()).hexdigest()
               for name in ('TeensyHidProxy.ino.hex','TeensyHidProxy.ino.elf')}
    (BUILD/'provenance.json').write_text(json.dumps({'fqbn':FQBN,'platform':'1.62.0',
        'arduino_cli':cli,'source_sha256':sources,'core_sha256':core,'artifacts':artifacts},indent=2)+'\n')
