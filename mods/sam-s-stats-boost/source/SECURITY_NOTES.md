# Security Notes

The ASI is an x64 DLL built from the included C++ and assembly source. Diagnostics use standard KERNEL32 imports. With DebugLog=0, the periodic log worker stays off. The mod resolves its runtime APIs from already loaded modules, validates the exact DS2 executable header, checks unique producer signatures and patch-site bytes, and fails closed on a mismatch.

It does not edit save files, contact the network, launch external processes, or write outside its sibling INI/log paths. All progression changes are committed through DS2's original play-record mutators.
