#!/usr/bin/env python3
"""One-command install: isolated esptool, auto-port discovery, firmware and USB provisioning."""
import argparse
import json
import os
import subprocess
import sys
import time
import venv
import hashlib
import select
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def tool_python():
    env=ROOT/'.installer-venv'
    python=env/('Scripts/python.exe' if os.name=='nt' else 'bin/python')
    if not python.exists():
        print('Preparing the firmware installer environment...')
        venv.EnvBuilder(with_pip=True).create(env)
    check=subprocess.run([str(python),'-c','import esptool,serial'],capture_output=True)
    if check.returncode:
        subprocess.run([str(python),'-m','pip','install','esptool==5.1.0'],check=True)
    return python

def device_port(python):
    code='import serial.tools.list_ports,json; print(json.dumps([{"device":p.device,"vid":p.vid} for p in serial.tools.list_ports.comports()]))'
    ports=json.loads(subprocess.check_output([str(python),'-c',code],text=True))
    candidates=[p['device'] for p in ports if p['vid'] in (0x303A,0x10C4,0x1A86)]
    if len(candidates)==1:
        return candidates[0]
    raise RuntimeError('Specify --port: '+(', '.join(p['device'] for p in ports) or 'no serial ports found'))

class _MacConfigConnection:
    """Open USB configuration transport without toggling DTR/RTS."""
    def __init__(self, port, timeout=0.4):
        import termios
        import tty
        self.fd=os.open(port,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK)
        try:
            tty.setraw(self.fd,termios.TCSANOW)
            attrs=termios.tcgetattr(self.fd)
            attrs[2]|=termios.CLOCAL|termios.CREAD
            attrs[2]&=~termios.HUPCL
            attrs[4]=attrs[5]=termios.B115200
            termios.tcsetattr(self.fd,termios.TCSANOW,attrs)
        except BaseException:
            os.close(self.fd)
            raise
        self.timeout=timeout
        self.buffer=b''

    def __enter__(self):return self
    def __exit__(self,*args):os.close(self.fd)

    def write(self,data):
        sent=0
        while sent<len(data):
            _,ready,_=select.select([],[self.fd],[],self.timeout)
            if not ready:raise OSError('USB configuration write timed out')
            n=os.write(self.fd,data[sent:])
            if not n:raise OSError('USB configuration connection ended')
            sent+=n
        return sent

    def readline(self):
        deadline=time.monotonic()+self.timeout
        while b'\n' not in self.buffer:
            remaining=deadline-time.monotonic()
            if remaining<=0:return b''
            ready,_,_=select.select([self.fd],[],[],remaining)
            if not ready:return b''
            chunk=os.read(self.fd,8192)
            if not chunk:raise OSError('USB configuration connection ended')
            self.buffer+=chunk
        line,self.buffer=self.buffer.split(b'\n',1)
        return line+b'\n'


def _config_connection(port):
    if sys.platform=='darwin':return _MacConfigConnection(port)
    import serial
    return serial.Serial(port,115200,timeout=0.4)


def provision(port, config_path):
    config=json.loads(Path(config_path).read_text())
    command=('FRAME_CONFIG '+json.dumps(config,ensure_ascii=False,separators=(',',':'))+'\n').encode()
    deadline=time.monotonic()+25
    attempted_port=port
    while time.monotonic()<deadline:
        try:
            with _config_connection(attempted_port) as connection:
                while time.monotonic()<deadline:
                    connection.write(command)
                    response=connection.readline()
                    # Never echo USB input or the config payload containing credentials.
                    if b'FRAME_CONFIG_OK' in response:
                        print('Device configuration imported over USB.');return
                    if b'FRAME_CONFIG_ERROR' in response:
                        raise RuntimeError('Device rejected the configuration import')
                    if b'FRAME_CONFIG_PRESENT' in response:
                        print('Existing configuration retained.');return
                    time.sleep(0.2)
        except OSError:
            import serial.tools.list_ports
            candidates=[p.device for p in serial.tools.list_ports.comports() if p.vid==0x303A]
            if len(candidates)==1:attempted_port=candidates[0]
            time.sleep(0.5)
    raise RuntimeError('Configuration import was not acknowledged. Restart the device and retry with --provision-only --config PATH.')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--port');p.add_argument('--profile',choices=['photopainter','e6_4in','e6_13in3'],default='photopainter');p.add_argument('--config',type=Path,help='External private JSON to import; never bundled in public firmware');p.add_argument('--skip-config',action='store_true');p.add_argument('--dry-run',action='store_true');p.add_argument('--provision-only',action='store_true');p.add_argument('--factory',action='store_true',help='First install: erase onboard flash before programming; TF card is untouched')
    args=p.parse_args()
    binary_dir=ROOT/'variants'/args.profile/'bin'
    artifacts=[binary_dir/name for name in ('bootloader.bin','partitions.bin','firmware.bin')]
    if args.config and not args.config.is_file():raise RuntimeError('Configuration file not found')
    if not args.provision_only and not all(f.exists() for f in artifacts):raise RuntimeError('Missing firmware binaries; use the complete installation ZIP.')
    checksums=json.loads((binary_dir/'checksums.json').read_text()) if not args.provision_only else {}
    for file in ([] if args.provision_only else artifacts):
        if hashlib.sha256(file.read_bytes()).hexdigest()!=checksums[file.name]:raise RuntimeError('Firmware checksum mismatch: '+file.name)
    if args.dry_run:
        print('Profile: '+args.profile+'; ESP32-S3 16MB: 0x0 bootloader; 0x8000 partitions; 0x20000 app; existing NVS preserved.');return
    python=tool_python()
    if Path(sys.prefix).resolve()!=python.parent.parent.resolve():
        subprocess.run([str(python),str(Path(__file__).resolve()),*sys.argv[1:]],check=True);return
    port=args.port or device_port(python)
    if not args.provision_only:
        probe=subprocess.run([str(python),'-m','esptool','--chip','esp32s3','--port',port,'flash-id'],capture_output=True,text=True,check=True)
        if 'Detected flash size: 16MB' not in probe.stdout:raise RuntimeError('This firmware requires an ESP32-S3 with 16MB flash; device check failed')
        print('Installing firmware on '+port)
        if args.factory:
            subprocess.run([str(python),'-m','esptool','--chip','esp32s3','--port',port,'erase-flash'],check=True)
        subprocess.run([str(python),'-m','esptool','--chip','esp32s3','--port',port,'--baud','460800','write-flash','--flash-mode','dio','--flash-freq','80m','--flash-size','16MB','0x0',str(artifacts[0]),'0x8000',str(artifacts[1]),'0x20000',str(artifacts[2])],check=True)
    if args.config and not args.skip_config:provision(port,args.config)
    print('Done. Short press KEY: next photo. Hold KEY 3 seconds: Wi-Fi update mode.')

if __name__=='__main__':
    try:main()
    except (RuntimeError,subprocess.CalledProcessError) as exc:
        print('Install failed: '+str(exc),file=sys.stderr);sys.exit(1)
