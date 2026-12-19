"""Les couleurs d’un masque restent intactes même lorsque l’émission vaut zéro."""
import pathlib
import struct
import subprocess
import tempfile
import zlib
import sys

def bloc(type_, data):
    return struct.pack('>I',len(data))+type_+data+struct.pack('>I',zlib.crc32(type_+data))

def verifier(exe, rep, dimension):
    # RGB non nuls sous A nul sur tous les pixels. Alterner les cinq filtres
    # PNG avec des octets constants pour exercer les cinq reconstructions.
    rgba = bytes((211, 37, 173, 0))
    ligne = rgba * dimension
    donnees = []
    for y in range(dimension):
        filtre = y % 5
        pred = [0]*len(ligne)
        for x in range(len(ligne)):
            a = ligne[x-4] if x >= 4 else 0
            b = ligne[x] if y else 0
            c = ligne[x-4] if y and x >= 4 else 0
            if filtre == 1: pred[x] = a
            if filtre == 2: pred[x] = b
            if filtre == 3: pred[x] = (a+b)//2
            if filtre == 4:
                p=a+b-c
                pred[x] = min((a,b,c), key=lambda v:abs(p-v))
        donnees.append(bytes((filtre,))+bytes((px-prev)%256 for px,prev in zip(ligne,pred)))
    pixels = b'\x89PNG\r\n\x1a\n'+bloc(b'IHDR',struct.pack('>2I5B',dimension,dimension,8,6,0,0,0))
    pixels += bloc(b'IDAT',zlib.compress(b''.join(donnees)))+bloc(b'IEND',b'')
    rep.joinpath('entree.png').write_bytes(pixels)
    subprocess.run((exe,rep/'entree.png',rep/'sortie.rgba'),check=True)
    assert (rep/'sortie.rgba').read_bytes() == rgba*512*512

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as d:
        rep = pathlib.Path(d)
        exe = rep/'masques'
        subprocess.run((sys.argv[1] if len(sys.argv)>1 else 'c++','-std=c++20','-O2',
           pathlib.Path(__file__).resolve().parents[1]/'moteur/Masques.cpp','-lz','-o',exe),check=True)
        for dim in (512,1024):
            verifier(exe,rep,dim)
    print("ORME : cinq filtres PNG, réduction 1024 → 512, RGB intact sous A = 0")
