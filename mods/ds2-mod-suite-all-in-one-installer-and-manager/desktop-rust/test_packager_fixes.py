
import hashlib, json, tempfile, unittest, zipfile, os, subprocess
from pathlib import Path
from package import validate_members, write_variant

def pe_fixture():
    h=bytearray(256)
    h[:2]=b"MZ"; h[60:64]=(128).to_bytes(4,"little")
    h[128:132]=bytes([80,69,0,0]); h[132:134]=(0x8664).to_bytes(2,"little")
    h[150:152]=(2).to_bytes(2,"little"); h[152:154]=(0x20b).to_bytes(2,"little")
    return h

class Tests(unittest.TestCase):
    def test_unsafe_names(self):
        for path in ("../outside.txt","payload/../../outside.txt","/root.txt","C:/x","payload\\\\x","payload/CON.txt","payload/AUX.log","payload/name.","payload/name ","payload/a:stream","payload//name","payload/./name","payload/COM¹.txt"):
            with self.subTest(path=path),self.assertRaisesRegex(ValueError,"Unsafe archive member"):
                validate_members({path:None},{})
    def test_case_conflicts_reserved_manifest_and_prefix(self):
        for members in ({"payload/a":None,"PAYLOAD/A":None},{"MANIFEST.JSON":None},{"payload":None,"payload/a":None}):
            with self.subTest(members=members),self.assertRaises(ValueError):
                validate_members(members,{})
    def test_missing_expected(self):
        with self.assertRaisesRegex(ValueError,"missing"):
            validate_members({"readme":None},{"payload/absent":""})
    def test_valid_output_is_byte_exact(self):
        with tempfile.TemporaryDirectory() as td:
            root=Path(td); out=root/"output"; out.mkdir()
            manager=root/"fixture"; manager.write_bytes(pe_fixture())
            ini=root/"config"; ini.write_bytes(b"test=1")
            name="payload/settings.ini"
            result=write_variant(out,"complete","test",{"DS2ModManager.exe":manager,name:ini},{name:hashlib.sha256(ini.read_bytes()).hexdigest()})
            archive=Path(result["archive"])
            with zipfile.ZipFile(archive) as z:
                self.assertEqual(z.read("DS2-Mod-Suite/"+name),ini.read_bytes())
                self.assertIsNone(z.testzip())
            self.assertEqual(list(out.glob(".publish-*")),[])
            self.assertEqual((out/"complete/DS2-Mod-Suite"/name).read_bytes(),ini.read_bytes())
            if os.name=="nt":
                # Output inherits the caller-chosen parent ACL instead of the
                # private temporary directory ACL.
                cmd=["powershell","-NoProfile","-Command",f"(Get-Acl -LiteralPath '{archive}').AreAccessRulesProtected"]
                result=subprocess.run(cmd,capture_output=True,text=True,check=True)
                self.assertEqual(result.stdout.strip().casefold(),"false")
if __name__=="__main__":unittest.main(verbosity=2)
