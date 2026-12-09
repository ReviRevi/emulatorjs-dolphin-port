# keytest (GBA)

A 512-byte GBA ROM that shows the pad state (KEYINPUT) as the backdrop colour, for netplay tests.

```sh
clang --target=armv4t-none-eabi -c keys.s -o keys.o && llvm-objcopy -O binary keys.o keys.gba
```
then pad to 512 bytes and fill the header (title KEYTEST, code KTST, 0x96 at 0xB2, complement check at 0xBD): see NOTES.md, Netplay.
