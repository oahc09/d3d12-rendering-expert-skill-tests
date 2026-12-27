"""Optional Linux→Windows PE cross-build; no Wine/GPU or external network required."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--cxx",required=True);p.add_argument("--objdump",default="objdump");a=p.parse_args()
root=Path(__file__).resolve().parents[1]
out={}
with tempfile.TemporaryDirectory() as td:
    for name,libs in (("queue_probe",["d3d12","dxgi"]),("window_clear",["d3d12","dxgi","user32"])):
        exe=Path(td)/(name+".exe")
        subprocess.run([a.cxx,"-std=c++17","-O2","-Werror","-municode","-DWIN32_LEAN_AND_MEAN","-DNOMINMAX",str(root/"runtime"/(name+".cpp")),*["-l"+v for v in libs],"-o",str(exe)],check=True)
        header=subprocess.check_output([a.objdump,"-f",str(exe)],text=True)
        imports=subprocess.check_output([a.objdump,"-p",str(exe)],text=True).casefold()
        if "pei-x86-64" not in header:raise RuntimeError("not x64 Windows PE")
        for lib in libs:
            if "dll name: "+lib+".dll" not in imports:raise RuntimeError("missing PE import "+lib)
        out[name]={"format":"PE32+ x64","importsChecked":libs}
print(json.dumps({"binaries":out,"windowsExecution":"NOT_RUN","MSVC":"NOT_RUN","hardwareGPU":"NOT_RUN"}))
