# Names

The original executable has no symbols. Every name in this repository is ours, chosen from what the code does. This
page says how a name is chosen and written.

Every function and global goes by its readable name, which is its symbol. The functions the compiler calls by names
of its own have readable names too, and their declarations give them the compiler's: `FillMemory` is declared with
`__asm__("memset")`. A field or an argument the code gives no role is called `reserved` or `unused`, with what is
known of it (`unusedProperty`).

## Types, fields and locals

Types, fields, parameters and locals are already ours, so they are renamed in place. The
header that holds a type is named after it in `snake_case` (`include/system/button_code.h` for
`ButtonCode`). A field line has no offset comment: the compiler lays the type out. Only a block of
the hardware's registers keeps its offsets (`include/sdk/dma_channel.h`), which the hardware fixes.

## How a name is written

| What | Style | Example |
| --- | --- | --- |
| a function | `PascalCase`, a verb first | `RegisterButtonCodes`, `AdvanceButtonCodes` |
| a global | `g_` and `camelCase` | `g_buttonCodes` |
| a type | `PascalCase`, a noun | `ButtonCode`, `PadRecord` |
| a field, a parameter, a local | `camelCase` | `length`, `pos`, `next` |
| a function-pointer type | the type it serves and `Fn` | `ButtonCodeFn` |
| a constant | `SCREAMING_SNAKE_CASE`, an enumerator of the type it is a value of, prefixed with that type's name | `PAUSE_MENU_PAGE_GAME_OVER`, `BUTTON_CODE_FLAG_INFINITE_CHARMS` |

A number with a meaning shown by the code (a menu page, a flag bit, an object's state) is written
as a named constant where the meaning is known: an `enum` named for what the values are, in the
header of the type or family they belong to (`include/ui/pause_menu_page.h`,
`include/system/button_code.h`), each enumerator with a comment where its name does not say enough. The compiler gives
the same code for the enumerator as for the number. A value whose meaning is not known stays a
number.

No name takes a Hungarian prefix: no `p` for a pointer, `a` for an array, `c` for a count, `grf`
for flags, `f` for a flag. The original developers wrote their identifiers that way, so a
Hungarian name here would look like theirs.

Names use American spelling, like the rest of the repository: `Color`, `Center`, `Gray`,
`Initializer`, `Normalize`, `Neighbor`, `Quantizer`, not `Colour`, `Centre`, `Grey`,
`Initialiser`, `Normalise`, `Neighbour`, `Quantiser`.

## Where a name comes from

A name says what the code is seen to do: what a function changes, what a type holds, how a field
is read and written. The commit or the comment beside it gives that evidence: the functions that read and
write it, the values it takes, what calls it.

Never take an internal name from memory of the original game's source, its prototype, another
decompilation or a port of it, whether it is a symbol, a type, a field or a file name. That holds
even when the name seems obviously right. If such a name comes to mind before the evidence does,
choose another word from the code. A name that only restates the address (`Fn16F588`) is better
than one remembered. Reviewers, human and agent, check new names against this before they land.

Names of the game's public content are allowed: its characters, items, levels, moves and modes,
as players know them from the game, its manual or guides (`ClockwerkBoss`, `LuckyCharmPickup`,
`ClueBottle`, `Vault`). Such a name is used only for what the code is shown to be, and its
evidence ties the code to it: what the code does, and where retail shows it (a string such as a
level's title, a debug code, a call such as `MarkBossBeaten`'s episode). A name inferred from
behavior alone says so ("probably"). This never extends to internal names:
nothing from the prototype, another decompilation or port, or memory of the original source's
symbols, types, fields or files.

The developers' commentary in the released game is public content too: a player hears it on the
disc. In *The Dread Swamp Path* it calls the guards with flashlights "smart guards", so the file
that holds them is `src/game/characters/smart_guard.cpp`.

One kind of name is retail's own: the type-name strings the C++ runtime's type information keeps
in `.rodata` (`9bad_alloc`, `13bad_exception`, `9exception`: a length, then the class's name).
GCC writes that string from the class's name, so a file that defines the class
holds retail's `.rodata` only under that name. Such a name is allowed only where retail's bytes
spell it and a source file needs it, and it is read from
retail's data, never remembered, and it opens no door to any other name. The one file name retail's
messages spell is allowed the same way: `989snd.c`, which the sound commands print, names
`src/game/audio/989snd.cpp`.
