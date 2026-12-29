#!/usr/bin/env python3
"""Offline PC interoperability audit using a separately supplied pinned
Fldigi source checkout. No RF, no sound device, no network, no upstream
code copied into this repository. Only the local temporary harness uses
original GPL functions; the checked-in fixture is measured tone indices
of our own original test text. Requires g++, ffmpeg and numpy.
"""
from pathlib import Path
import argparse
import hashlib
import re
import subprocess
import tempfile
import numpy as np

PARSER = argparse.ArgumentParser(description=__doc__)
PARSER.add_argument("fldigi_source", type=Path, help="Extracted upstream source at 61b97f4133c488063f3de1795c894d22d5032e8a")
args = PARSER.parse_args()
S = args.fldigi_source.resolve() / "src"
repo = Path(__file__).resolve().parents[1]
state = tempfile.TemporaryDirectory(prefix="galaxy-mfsk-fldigi-")
R = Path(state.name)
SHA = {
    "mfsk/mfsk.cxx": "784670f074bd49c2a6a291a9529e4057c1846f1e579a350a21855c652102c95b",
    "mfsk/interleave.cxx": "e23c357b0a2ec5d9ccd4bc38c046129de3d40f7967515ec1c01215cec708214f",
    "mfsk/mfskvaricode.cxx": "1b9780386bf19c330dc8fd35928625c27e7f57788882ad96b7b9fbbd4bee893a",
    "filters/viterbi.cxx": "a2ed3e1172b2f4408e6f14becaf3b0ef8cc92a72e7c5b7deca003f9f38d54f24",
    "misc/misc.cxx": "de5ea29c6f30e48e91de5dee54e8293ea877f025d3d8997fa57bcd955f80a572",
    "include/viterbi.h": "69c993c07d093656e1df4309e642e06cb38ce54bf95a2575097b83bd3c425b69",
    "include/interleave.h": "069e76e7618120d9d3be010fd76e1a2331e2ef1bc4470f36cd69c6ac5c84c285",
    "include/mfskvaricode.h": "5d1deced4f13773ae250a128e5e8e7a21e41db8098120bf07cb7cac6b3767c16",
    "include/mfsk.h": "757dbd829d95b9c53eb4a92a464552a9ad1581c4c3cc169472b0d4b910a99e25",
}
for path, digest in SHA.items():
    if hashlib.sha256((S / path).read_bytes()).hexdigest() != digest:
        raise SystemExit("Incorrect upstream source: " + path)

def function(src,name):
 s=(S/src).read_text(); i=s.index(name); start=s.rfind('\n',0,i)+1; b=s.index('{',i); k=b+1; depth=1
 while depth:
  if s[k]=='{':depth+=1
  elif s[k]=='}':depth-=1
  k+=1
 return s[start:k]+'\n'
code=r'''#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "viterbi.h"
#include "interleave.h"
#include "mfskvaricode.h"
constexpr double TWOPI=6.2831853071795864769;
struct mfsk {
 int samplerate=8000,symlen,symbits=4,numtones=16,preamble;
 unsigned bitshreg=0; int bitstate=0;
 double phaseacc=0,tonespacing,bandwidth,center,outbuf[512]{};
 bool reverse=false; FILE* file;
 encoder storage{7,0x6d,0x4f}; encoder* enc=&storage;
 interleave inter{4,10,INTERLEAVE_FWD}; interleave* txinlv=&inter;
 mfsk(int mode,double c,FILE* f):symlen(mode==16?512:mode==32?256:128),preamble(mode==64?180:107),tonespacing(8000./symlen),bandwidth(15*tonespacing),center(c),file(f){}
 double get_txfreq_woffset(){return center;}
 void transmit(double* buf,int n){for(int i=0;i<n;++i){int16_t v=std::lround(12000*buf[i]);fwrite(&v,2,1,file);}}
 void put_echo_char(int){}
 void sendsymbol(int);void sendbit(int);void sendchar(unsigned char);void sendidle();void flushtx(int);void clearbits();
};
'''
# Exact source implementations, including Fldigi Gray convention and encoder.
for src,names in [('misc/misc.cxx',['unsigned long hweight32(', 'int parity(', 'unsigned char grayencode(']),('filters/viterbi.cxx',['encoder::encoder(', 'encoder::~encoder(', 'int encoder::encode(', 'void encoder::init(']),('mfsk/mfsk.cxx',['void mfsk::sendsymbol(', 'void mfsk::sendbit(', 'void mfsk::sendchar(', 'void mfsk::sendidle(', 'void mfsk::flushtx(', 'void mfsk::clearbits('])]:
 for name in names:code+=function(src,name)
code+=r'''
int main(int argc,char**argv){
 if(argc!=4)return 2;
 FILE* out=fopen(argv[3],"wb");
 if(!out)return 2;
 mfsk m(atoi(argv[1]),atof(argv[2]),out);
 m.clearbits();for(int i=0;i<m.preamble/3;++i)m.sendbit(0);
 m.sendchar('\r');m.sendchar(2);m.sendchar('\r');
 std::string lead="The blue receiver listens to numbers 1234567890 and letters ABCDEFGHIJKLMNOPQRSTUVWXYZ. The little radio watches the quiet night sky. ";
 for(int i=0;i<3;i++)for(unsigned char c:lead)m.sendchar(c);
 std::string payload="GALAXY OS REFERENCE CHECK 1234567890. The receiver heard this exact sentence. END OF TEST.";
 for(unsigned char c:payload)m.sendchar(c);
 m.sendchar('\r');m.sendchar(4);m.sendchar('\r');m.flushtx(m.preamble);
 fclose(out);
}
'''
(R/'probe.cpp').write_text(code)
(R/'config.h').touch()
subprocess.run(['g++','-std=gnu++17','-O2','-I'+str(R),'-I'+str(S/'include'),str(R/'probe.cpp'),str(S/'mfsk/interleave.cxx'),str(S/'mfsk/mfskvaricode.cxx'),'-o',str(R/'probe')],check=True)

# Independent PCM measurement and end-to-end receive audit.
receiver = r'''#include "MfskCenterSearch.h"
#include "MfskSymbolTiming.h"
#include "MfskBitstream.h"
#include "MfskVaricode.h"
#include "MfskFldigiReferenceFixture.h"
#include <fstream>
#include <iostream>
#include <string>
#include <cassert>
using namespace mfsk;
int main(int argc,char**argv){
 if(argc!=4)return 2;
 int m=atoi(argv[1]),rate=atoi(argv[2]);
 Mode mode=m==16?Mode::Mfsk16:m==32?Mode::Mfsk32:Mode::Mfsk64;
 CenterSearch center;SymbolTiming timing;Bitstream fec;VaricodeRx parser;
 assert(center.configure(mode,1500,rate));
 std::ifstream in(argv[3],std::ios::binary);
 assert(in); int16_t v=0;float c=0;bool lockedCenter=false;size_t t=0,locks=0,loss=0,erasures=0;std::string txt;
 while(in.read(reinterpret_cast<char*>(&v),2)){
  ++t;
  if(!lockedCenter){if(center.push(v,c)){lockedCenter=true;assert(timing.configure(mode,c,rate,true));std::cout<<"center "<<c<<" at "<<double(t)/rate<<"s\n";}continue;}
  SymbolMetrics met;
  auto event=timing.push(v,met);
  if(event==TimingEvent::Acquired){++locks;fec.reset();parser.reset();std::cout<<"acquired at "<<double(t)/rate<<"s\n";}
  else if(event==TimingEvent::Lost){++loss;fec.reset();parser.reset();lockedCenter=false;center.reset();std::cout<<"lost at "<<double(t)/rate<<"s\n";}
  else if(event==TimingEvent::Symbol||event==TimingEvent::Erasure){
    SoftBit q[4]{};
    if(event==TimingEvent::Symbol)for(unsigned j=0;j<4;++j)q[j]=quantizeSoft(met.soft[j]);else ++erasures;
    bool bits[2]{};auto n=fec.push(q,bits);
    for(unsigned j=0;j<n;++j){auto e=parser.push(bits[j]);if(e.kind==VaricodeKind::TextOctet||e.kind==VaricodeKind::Control)txt+=char(e.byte);}
  }
 }
 std::cout<<"Locks "<<locks<<" Loss "<<loss<<" Erasures "<<erasures<<" bytes "<<txt.size()<<"\n"<<txt<<"\n";
 const std::string expected=mfsk_reference::kExpectedTail;
 const auto pos=txt.find(expected);
 if(pos==std::string::npos||locks!=1||loss>1||erasures||txt.size()-pos-expected.size()>3)return 1;
 for(size_t i=pos+expected.size();i<txt.size();++i)if(txt[i]!='\r'&&txt[i]!='\x04')return 1;
 return 0;
}
'''

(R / "receive.cpp").write_text(receiver)
firmware = repo / "firmware/galaxy-os"
subprocess.run(["g++", "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic",
                "-I" + str(firmware / "src/digital/mfsk"), "-I" + str(firmware / "tests"),
                str(R / "receive.cpp"), "-o", str(R / "receive")], check=True)
fixture = (firmware / "tests/MfskFldigiReferenceFixture.h").read_text()
for mode, size, rate in [(16,512,4000),(32,256,4000),(64,128,6000)]:
    pcm = R / f"m{mode}.raw"
    subprocess.run([str(R / "probe"), str(mode), "1500", str(pcm)], check=True)
    windows = np.fromfile(pcm, dtype="<i2").reshape(-1, size)
    frequencies = 1500 + (np.arange(16)-7.5)*8000/size
    power = abs(windows @ np.exp(-2j*np.pi*np.arange(size)[:,None]*frequencies[None,:]/8000))**2
    ordered = np.sort(power, axis=1)
    if np.min(ordered[:,-1]/np.maximum(ordered[:,-2],1)) < 100:
        raise SystemExit("Ambiguous measured tone")
    trace = "".join(format(t, "x") for t in power.argmax(axis=1))
    field = "kToneTrace64" if mode == 64 else "kToneTrace16And32"
    expected = "".join(re.findall(r'"([0-9a-f]+)"', fixture.split(field + "[] =",1)[1].split(";",1)[0]))
    if trace != expected:
        raise SystemExit("Independent tone trace does not match fixture")
    print(f"MFSK{mode}: {len(trace)} independent PCM-derived symbols; tone trace SHA256 {hashlib.sha256(trace.encode()).hexdigest()}", flush=True)
    resampled = R / f"r{mode}.raw"
    subprocess.run(["ffmpeg","-loglevel","error","-y","-f","s16le","-ar","8000","-ac","1","-i",str(pcm),"-ar",str(rate),"-f","s16le",str(resampled)],check=True)
    result = subprocess.run([str(R/"receive"),str(mode),str(rate),str(resampled)], check=True, stdout=subprocess.PIPE)
    print(result.stdout.split(b"\n",3)[:3], flush=True)
print("All three independent Fldigi modem-component PCM tests passed.")
