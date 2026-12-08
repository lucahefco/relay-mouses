"""Inspect the actual linked ELF USB descriptors; no third-party dependencies."""
import argparse
from pathlib import Path
import struct


def symbols(path):
    data=Path(path).read_bytes()
    if data[:6]!=b'\x7fELF\x01\x01':raise ValueError('Expected little-endian ELF32')
    offset=struct.unpack_from('<I',data,32)[0]
    size,count=struct.unpack_from('<HH',data,46)
    sections=[struct.unpack_from('<10I',data,offset+i*size) for i in range(count)]
    result={}
    for section in sections:
        if section[1]!=2:continue
        strings=sections[section[6]]
        names=data[strings[4]:strings[4]+strings[5]]
        for position in range(section[4],section[4]+section[5],section[9]):
            name,value,length,info,other,index=struct.unpack_from('<IIIBBH',data,position)
            if not length or not 0<index<len(sections):continue
            entry=sections[index]
            start=entry[4]+value-entry[3]
            label=names[name:names.find(b'\0',name)].decode()
            result[label]=data[start:start+length]
    return result


def verify(current, previous=None):
    new=symbols(current);old=symbols(previous) if previous else new
    assert new['mouse_report_desc']==old['mouse_report_desc'],'Mouse report format changed'
    assert not any('seremu' in name.lower() for name in new),'SEREMU symbols remain'
    device = new['device_descriptor']; previous_device = old['device_descriptor']
    assert device[8:12] == bytes.fromhex('c0168204'), 'Unallocated VID/PID must not be substituted'
    assert device[:12] + device[14:] == previous_device[:12] + previous_device[14:], 'Device ID/serial indices changed'
    assert device[12:14] == bytes((0x17, 0x00)), 'Expected Relay 0.1.7 BCD MMmp revision'
    for key in ('usb_config_descriptor_480','usb_config_descriptor_12'):
        descriptor=new[key]
        assert len(descriptor)==34 and descriptor[4]==1,'Expected one interface'
        assert int.from_bytes(descriptor[2:4],'little')==len(descriptor)
        assert descriptor[6:9] == bytes((4, 0x80, 50)), 'Configuration label/bus power/100mA mismatch'
        entries=[];offset=0
        while offset<len(descriptor):
            length=descriptor[offset];assert length>=2
            entries.append(descriptor[offset:offset+length]);offset+=length
        interfaces=[e for e in entries if e[1]==4]
        endpoints=[e for e in entries if e[1]==5]
        assert len(interfaces)==1 and interfaces[0][2:8]==bytes((0,0,1,3,0,0))
        assert interfaces[0][8] == 5, 'Interface label missing'
        assert endpoints==[bytes((7,5,0x82,3,8,0,1))],'Mouse endpoint changed'
        assert endpoints[0] in old[key],'Polling or packet capacity changed'
    assert 'Relay Mouses'.encode('utf-16le') in new['usb_string_manufacturer_name']
    assert 'Relay Mouse'.encode('utf-16le') in new['usb_string_product_name']
    for symbol, label in (('relay_configuration_name', 'Relay Mouse Configuration'), ('relay_interface_name', 'Relay Mouse Input')):
        encoded = label.encode('utf-16le')
        assert new[symbol] == bytes((len(encoded)+2,3)) + encoded, 'Invalid string descriptor'
    table = new['usb_descriptor_list']
    entries = [struct.unpack_from('<HHIH', table, i) for i in range(0,len(table),12)]
    for index in (4,5):
        match = [e for e in entries if e[:2] == (0x0300+index,0x0409)]
        assert len(match)==1 and match[0][2] != 0, 'String lookup missing/ambiguous'
    assert len(new['usb_string_serial_number_default']) == 30, 'Relay serial descriptor capacity changed'
    print('PASS compiled ELF: one mouse interface, one interrupt IN endpoint, no SEREMU;')
    if previous:
        print('mouse report, IDs, serial indices, packet capacity and polling interval unchanged.')
    print('Relay revision 0x0017, labels and bus-powered 100mA declaration verified at both speeds.')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('current',type=Path);parser.add_argument('previous',type=Path,nargs='?')
    args=parser.parse_args();verify(args.current,args.previous)
