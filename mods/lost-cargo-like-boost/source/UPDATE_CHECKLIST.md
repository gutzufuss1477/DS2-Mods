# Update checklist

Do not use the mod after a DS2 executable update until revalidated.

Build the protected release and isolated tests from the repository root:

```powershell
python tools/native/build_suite.py --output build/reported-bugs-20261207
& ./build/reported-bugs-20261207/lost-cargo-regression-tests/lost-cargo-regression-tests.exe
python validation/reported-bugs-20261207/probe_context.py --fixed
```

The probe loads only the locally built ASI in a disposable process and targets a
suspended test thread. It does not attach to DS2. The historical unprotected
`scripts/build-llvm.ps1` is not the release build path for version 1.1.2.

1. Confirm the DS2.exe PE timestamp and SizeOfImage still match the source guards.
2. Verify the Lost Cargo writer `DS2.exe+0x1E1335D` and caller `+0x1E14C74` with a read-only debugger trace.
3. Verify the Connection-update AOB remains unique.
4. Verify a regular order is excluded.
5. Verify one Lost Cargo return receives the configured Like bonus only once.
6. Verify the matched Facility Connection Points increase by the same configured amount.
7. Verify normal DS2 star progression occurs without a direct level override.
