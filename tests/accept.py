import argparse
import json
import subprocess
import sys
import unittest
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("candidate",type=Path)
root=p.parse_args().candidate.resolve()
def cli(*args):
    r=subprocess.run([sys.executable,str(root/"tools/d3d12.py"),*args],capture_output=True,text=True,encoding="utf-8")
    if r.returncode: raise AssertionError((r.returncode,r.stderr,r.stdout))
    return json.loads(r.stdout)
class Acceptance(unittest.TestCase):
    def test_registry(self):
        v=cli("validate")
        self.assertEqual(v["status"],"VALID")
        self.assertGreaterEqual(v["indexedDeclarations"],30)
    def test_mixed_fault_first(self):
        self.assertEqual(cli("route","异步 Bloom 花屏 性能")["route"],"diagnosis")
    def test_routes(self):
        for name,query in [("implementation","实现 triangle"),("concept","什么是队列"),("case","案例复盘"),("architecture","RenderGraph 架构"),("api","ID3D12Fence API"),("performance","带宽很高"),("migration","Vulkan 迁移到 D3D12")]:
            with self.subTest(name=name):
                r=cli("route",query)
                self.assertEqual(r["route"],name)
                self.assertIn('<a id="'+name+'">',(root/r["fallback"]).read_text(encoding="utf-8"))
    def test_foreign_api(self):
        self.assertEqual(cli("route","Metal 黑屏")["status"],"OUT_OF_SCOPE")
    def test_known_unknown(self):
        r=cli("api","ID3D12CommandQueue")
        self.assertIn("microsoft/DirectX-Headers/blob/",r["source"])
        self.assertTrue(r["source"].endswith("#L"+str(r["line"])))
        self.assertEqual(r["runtimeSupport"],"NOT_TESTED")
        self.assertEqual(cli("api","ID3D12SomethingImaginary")["status"],"UNKNOWN")
    def test_doctor(self):
        r=cli("doctor")
        self.assertEqual(r["hardware"],"NOT_RUN")
        self.assertEqual(r["warp"],"NOT_RUN")
if __name__=="__main__":
    unittest.main(argv=[sys.argv[0]],verbosity=2)
