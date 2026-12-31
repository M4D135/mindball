"""Rejouer avec python3 ricochey.py /chemin/du/depot-git-ricochey."""
from pathlib import Path
import subprocess as sp
import tempfile
import sys
import hashlib
import os

base = "b7a946b8b398b124df78c1fe62817bdc0f51f237"
win = "c2c764bc5544cd12c709d1a42e02efc1e00912d1"
core = Path(__file__).resolve().parents[1] / "arcade/src/core.rs"
repo = Path(sys.argv[1]).resolve()
cpp = r"""
#include "RicocheySimulation.h"
#include <cstdio>
template<class T> void emit(T v){ fwrite(&v,sizeof(v),1,stdout); }
int main(){
    FRicocheySimulation sim;
    for(int d=0;d<3;d++){
        sim.SetDifficulty(d);
        for(int i=0;i<160;i++){ emit(sim.LaunchSpeed(i)); emit(sim.BallSpeedCap(i)); emit(sim.StageTimeBudget(i)); }
    }
    sim.SetDifficulty(1);
    unsigned r=54;
    auto rand1=[&](){ r=1664525u*r+1013904223u; return double(r)/2147483648.-1.; };
    for(int n=0;n<512;n++){
        FVector2D b{rand1()*.92,rand1()*.78}, v{rand1()*8,rand1()*8}, spin{rand1()*18,rand1()*18};
        float depth=1700.f+float(rand1()*1700), vz=float(rand1()*2950);
        if(n%4==0)spin={0.,0.};
        if(n%4==1)spin={.0001f,-.0001f};
        if(n%4==2)spin={.0001,-.0001};
        if(n<8){
            b={.92f,-.78f}; v={n&1?1.:0.,n&2?-1.:0.}; spin={0.,0.};
            depth=n&4?3400.f:0.f; vz=0;
        }
        sim.WorldHalfExtents={n%7==0?40.:564.125,n%5==0?80.:260.375};
        auto state=[&](){emit(b.X);emit(b.Y);emit(v.X);emit(v.Y);emit(spin.X);emit(spin.Y);emit(depth);emit(vz);};
        emit(sim.WorldHalfExtents.X); emit(sim.WorldHalfExtents.Y); state();
        for(int k=0;k<512;k++){
            sim.State.Speed=k==0?0.f:float(600+rand1()*600);
            sim.Events.Reset();
            sim.StepBallPhysics(b,v,depth,vz,spin,float(sim.FixedDeltaSeconds));
            unsigned char mask=0;
            for(auto& e:sim.Events)mask|=e.Type==ERicocheySimEvent::WallBounce?e.Aux:4;
            emit(sim.State.Speed); emit(mask); state();
        }
    }
}
"""
rust = r"""
use ricochey::{Ball,ricochey_time,ricochey_launch,ricochey_cap};
use std::io::{self, Read};
fn main(){
    let mut input=io::stdin().lock();
    macro_rules! read { ($t:ty)=>{{
        let mut buf=[0;std::mem::size_of::<$t>()];
        input.read_exact(&mut buf).unwrap();
        <$t>::from_le_bytes(buf)
    }}}
    for d in 0..3 {
        for i in 0..160 {
            assert_eq!(ricochey_launch(i,d).to_bits(),read!(u32),"launch {d} {i}");
            assert_eq!(ricochey_cap(i,d).to_bits(),read!(u32),"cap {d} {i}");
            assert_eq!(ricochey_time(i).to_bits(),read!(u32),"time {d} {i}");
        }
    }
    let mut counts=[0usize;8];
    for n in 0..512 {
        let (hx,hy)=(read!(f64),read!(f64));
        let mut b=Ball{x:read!(f64),y:read!(f64),vx:read!(f64),vy:read!(f64),
            sx:read!(f64),sy:read!(f64),depth:read!(f32),vz:read!(f32)};
        for k in 0..512 {
            let m=b.step(read!(f32),hx,hy);
            assert_eq!(m, read!(u8),"mask {n}/{k}");
            counts[m as usize]+=1;
            for v in [b.x,b.y,b.vx,b.vy,b.sx,b.sy] {assert_eq!(v.to_bits(),read!(u64),"XY {n}/{k}");}
            for v in [b.depth,b.vz] {assert_eq!(v.to_bits(),read!(u32),"Z {n}/{k}");}
        }
    }
    assert!(counts.iter().all(|&x|x>0));
    assert_eq!(input.read(&mut [0]).unwrap(),0);
    println!("PASS 3 x 160 launch + cap + time, 262144 steps, eight fields bit-exact. Masks 0..7: {counts:?}");
}
"""
port=core.parents[2]
sp.run(['cargo','build','--release','--locked','-p','ferro-rendu','-p','ferro-nuanceurs'],cwd=port,check=True)
lib=Path(os.environ.get('CARGO_TARGET_DIR',port/'target'))/'release'
deps=('-L','dependency='+str(lib/'deps'))
with tempfile.TemporaryDirectory() as tmp:
    d = Path(tmp)
    files = ["heritage/moteur/Public/RicocheyModeCatalog.h", "Simulation.cpp", "CoreMinimal.h", "heritage/moteur/Private/RicocheySimulation.cpp",
             "heritage/moteur/Public/RicocheySimulation.h", "heritage/moteur/Public/RicocheyOriginalArtSpec.h"]
    for file in files:
        def get(ref):
            return sp.check_output(["git","-C",repo,"show",ref+":source/ferro/"+file])
        data = get(base)
        assert data == get(win), file
        (d/file).parent.mkdir(exist_ok=True,parents=True)
        (d/file).write_bytes(data)
    (d/"oracle.cpp").write_text(cpp)
    (d/"main.rs").write_text(rust)
    (d/"ricochey_core.rs").write_bytes(core.read_bytes())
    def run(*cmd, **kwargs):
        sp.run(cmd,cwd=d,check=True,**kwargs)
    run("clang++","-std=c++20","-O2","-ffp-contract=off","-fno-access-control","-I.","-Iheritage/moteur/Public","Simulation.cpp","oracle.cpp","-o","oracle")
    with (d/"ref").open("wb") as stream:
        run("./oracle",stdout=stream)
    run("rustc","--edition=2021","--test","-O","ricochey_core.rs","-o","tests")
    run("./tests")
    run("rustc","--edition=2021","--crate-type=lib","--target=x86_64-pc-windows-gnu","-O","ricochey_core.rs")
    for mode in ("0","3"):
        run("rustc","--edition=2024","-C","opt-level="+mode,"--crate-type=rlib","--crate-name=ricochey",*deps,"--extern","ferro_nuanceurs="+str(lib/"libferro_nuanceurs.rlib"),"--extern","ferro_rendu="+str(lib/"libferro_rendu.rlib"),str(core.with_name("lib.rs")))
        run("rustc","--edition=2024","-C","opt-level="+mode,*deps,"--extern","ricochey=libricochey.rlib","main.rs")
        with (d/"ref").open("rb") as stream:
            run("./main",stdin=stream)
    print("Mac",base,"Windows",win)
    print("ricochey_core.rs SHA256", hashlib.sha256(core.read_bytes()).hexdigest())
