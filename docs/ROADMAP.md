# Roadmap

## Done

- **The game is source.** `make` builds the NTSC-U and the PAL executable from this repository with the original
  toolchain. Both boot and play in PCSX2 with their discs ([BUILDING.md](BUILDING.md)).
- **It is the game's source.** It builds both retail executables byte for byte
  ([matching/README.md](../matching/README.md)).
- **The assembly and the VU microprograms are our own** ([BUILDING.md](BUILDING.md),
  [VU_MICROCODE.md](VU_MICROCODE.md)).
- **Names.** Every function, global and type has a readable name ([NAMING.md](NAMING.md)).
- **The disc's data.** How the game finds its data, and the formats of the levels, the sound banks and PAL's texts
  ([DISC.md](DISC.md)); what every object class and event kind is in the game ([OBJECTS.md](OBJECTS.md)).
- **Pointer-sized integers.** Where the code keeps an address in an integer, the integer is `sptr` or `uptr`
  ([PORTING.md](PORTING.md)).

## Next

None of it changes the game: both versions keep their match.

1. **Types.** 30 fields of `include/` are typed `void*`: 12 empty method slots; generic lists, callback contexts and
   arguments whose kind the function or a tag chooses (`ObjectList`, `ListLink`, `ObjectCallback`, `QueuedCall`,
   `ScriptValue::p`, `ScriptBoundMethod::self`, `HitRequest::context`, `CameraControllerEntry::argument`,
   `MeshFeature::any`); the libraries' callback arguments; and the C++ runtime's handler tables.
2. **The disc's data.** The roles the code does not show, and the sound banks' fields only the IOP's sound driver
   uses.
3. **What a 64-bit port needs to know** ([PORTING.md](PORTING.md)); the port itself is a project of its own. Left to
   describe: the script values' handles, the hardware layers (graphics, DMA, the
   IOP and its sound driver), and the structures' size checks, which assume 4-byte pointers.
