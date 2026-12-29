"""Check the actual manual download and upgrade settings without starting DS2."""
import ctypes as C
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile

root = Path(__file__).resolve().parents[2]
core = "DS2VehicleCore.asi"
hill, speed, cargo = "PickupTruckHillAssist.ini", "VehicleSpeedBoost.ini", "TruckCargoProtection.ini"
fixture = C.WinDLL(str(root / "source/build/vehicle_tests.dll"))
config = fixture.TestModuleConfig
config.argtypes = [C.c_void_p, C.POINTER(C.c_float)]
config.restype = C.c_int
free = C.WinDLL("kernel32").FreeLibrary
free.argtypes = [C.c_void_p]
free.restype = C.c_int

with ZipFile(root / "dist/Vehicle_Enhancements_2.1.0.zip") as archive, TemporaryDirectory() as tmp:
    assert sorted(archive.namelist()) == sorted([core, hill, speed, cargo])
    assert archive.read(core) == (root / "source/build" / core).read_bytes()
    for name in (hill, speed, cargo):
        assert archive.read(name) == (root / "source/config" / name).read_bytes()
    folder = Path(tmp)
    module = C.WinDLL(archive.extract(core, folder))
    values = (C.c_float * 5)()
    try:
        for mask in range(8):
            for bit, name in enumerate((hill, speed, cargo)):
                if mask & (1 << bit):
                    archive.extract(name, folder)
                else:
                    (folder / name).unlink(missing_ok=True)
            assert config(module._handle, values) == mask, mask
        assert list(values) == [4.0, 1.5, 1.5, 1.5, 1.5]

        # A v2 user keeps custom INIs. A test1 user can keep protection disabled.
        (folder / hill).write_text("[HillAssist]\nEnabled=1\nGripPercent=325\n")
        (folder / speed).write_text(
            "[VehicleSpeedBoost]\nEnabled=1\nTruckNormalRoadSpeedPercent=125\n"
            "BikeNormalSpeedPercent=100\nTruckBoostTopSpeedPercent=200\nBikeBoostTopSpeedPercent=175\n")
        assert config(module._handle, values) == 7
        assert list(values) == [3.25, 1.25, 1.0, 2.0, 1.75]
        (folder / cargo).write_text("[TruckCargoProtection]\nEnabled=0\n")
        assert config(module._handle, values) == 3
        assert list(values) == [3.25, 1.25, 1.0, 2.0, 1.75]
    finally:
        free(module._handle)
print("PASS: flat ASI + three INIs, 8 module combinations, defaults, custom values and cargo opt-out")
