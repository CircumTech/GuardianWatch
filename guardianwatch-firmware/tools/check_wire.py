"""Host checks for the C proof and CRC routines. Needs cc and OpenSSL headers."""
import csv
import hashlib
import hmac
import os
from pathlib import Path
import subprocess
import tempfile
import uuid
from provision import generate

root = Path(__file__).resolve().parents[1]
ble = (root/'components/ble_manager/ble_manager.c').read_text()
dm = (root/'components/data_manager/data_manager.c').read_text()
constants = (root.parent/'guardianwatch/lib/config/constants.dart').read_text().lower()
for line in ble.splitlines():
    if '_uuid[16] = {' in line:
        raw = bytes(int(s,16) for s in line.split('{')[1].split('}')[0].split(','))
        assert str(uuid.UUID(bytes=raw[::-1])) in constants

def arr(b):
    return '{' + ','.join(map(str,b)) + '}'

# Public deterministic fixture only.
msg = bytes(range(40))
def mac(role):
    return hmac.digest(bytes(range(32)), bytes([role])+msg, hashlib.sha256)

harness = """
#include <assert.h>
#include <openssl/hmac.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define ESP_OK 0
#define IDX_CHAR_RESP_VAL 0
static int s_handles[1]={0};
static uint8_t s_resp_value[32];
static int esp_ble_gatts_set_attr_value(int h,int n,const uint8_t *p) {
    return h==0 && n==32 && p==s_resp_value ? 0 : 1;
}
static int security_compute_response(uint8_t *msg,size_t size,uint8_t *out,size_t *n){
    uint8_t key[32];
    for(int i=0;i<32;i++)key[i]=i;
    unsigned int len=0;
    if (!HMAC(EVP_sha256(),key,32,msg,size,out,&len))return 1;
    *n=len;
    return 0;
}
"""
harness += f"""
static uint8_t s_dev_id_value[8]={arr(msg[:8])};
static uint8_t s_nonce[16]={arr(msg[8:24])};
static uint8_t proof[48]={arr(msg[24:]+mac(1))};
static uint8_t reply[32]={arr(mac(2))};
"""
for source, function in [(ble,'static bool verify_client'),(dm,'uint16_t gw_crc16')]:
    start = source.index(function)
    harness += source[start:source.index('\n}',start)+2]+'\n'
harness += """
int main(void){
    assert(gw_crc16((const uint8_t*)"123456789",9)==0x4b37);
    assert(verify_client(proof));
    assert(memcmp(s_resp_value,reply,32)==0);
    s_nonce[0]^=1;
    assert(!verify_client(proof));
    s_nonce[0]^=1;
    memcpy(proof+16,reply,32);
    assert(!verify_client(proof));
    return 0;
}
"""
with tempfile.TemporaryDirectory() as td:
    p = Path(td)/'unit.csv'
    generate(p)
    with p.open() as f:
        rows=list(csv.reader(f))
    assert len(bytes.fromhex(rows[2][3]))==8 and len(bytes.fromhex(rows[3][3]))==32
    if os.name=='posix':
        assert p.stat().st_mode & 0o077 == 0
    try:
        generate(p)
    except FileExistsError:
        pass
    else:
        raise AssertionError('overwrote key')
    subprocess.run(['cc','-x','c','-','-o',td+'/check','-lcrypto'],input=harness,text=True,check=True)
    subprocess.run([td+'/check'],check=True)
print('Provisioning, UUID, C proof and CRC checks passed')
