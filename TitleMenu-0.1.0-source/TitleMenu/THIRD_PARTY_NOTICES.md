# Third-party notices

Runtime ZIPs place the full license texts in their `licenses` directory.

## Script runtime framework — MIT

Copyright (c) 2026 Ethan Aldrich.

Source revision: `1328ab43e09f8193a941a4909dd22ff9f5b419ee`.
[Stable source reference](https://api.github.com/repositories/1478483229/git/commits/1328ab43e09f8193a941a4909dd22ff9f5b419ee).
The full copyright and license text is in `third_party/titlehook/LICENSE.txt`.

The adapted runtime is distributed here as TitleHook. Changes include neutral
names and messages, image discovery by PE identity, a plugin shutdown callback
before hot reload, input call-through publication before hook activation,
and a minimal offline build. The original framework's generated native
wrappers and dispatch table retain their separate database license below.

## Native interface database — CC BY 4.0

Creators: modpapi and contributors.
[Original licensed material, stable content reference](https://api.github.com/repositories/1472797081/git/blobs/cd0a6a00e6f1247447e8ddd38632ccf412fdf897).
Source revision: `505c54a`; database build identifier: `1794606036`.

`third_party/titlehook/sdk/inc/natives.h` and
`third_party/titlehook/src/native_table.inc` are adapted from this database.
The framework previously generated C++ wrappers and a dispatch-name table
from the database. This distribution changes their branding and commentary;
native identifiers and binding records are preserved.

Licensed under [Creative Commons Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).
The full license, including its warranty disclaimer, is preserved in
`third_party/titlehook/LICENSE-NativeDB.txt`. These credits and source
references must accompany redistributed copies of the derived material.

## MinHook 1.3.3 — BSD 2-Clause

Copyright (C) 2009–2017 Tsuda Kageyu.
[Source](https://github.com/TsudaKageyu/minhook/tree/v1.3.3).
Full copyright, redistribution conditions and warranty disclaimer, including
the bundled disassembler notices, are in `third_party/minhook/LICENSE.txt`.
