# neoaa
Open-Source Apple Archive CLI tool for Linux, macOS, and Windows using [libNeoAppleArchive](https://github.com/0xilis/libNeoAppleArchive). Primarily for AAR/YAA use, albeit the `extract` command does support AEA files if they are unencrypted (ex Xcode AEAs).

# Dependencies

- OpenSSL
- liblzma
- zlib

**Notice for Windows users:** Some Apple Archives (for example, Xcode betas from AEAs) may have longer file paths than the supported 260 byte paths on Windows. Because of this, it's highly recommended to change your registry to allow LongPathsEnabled if you plan on extracting these on Windows.

# Building on OS X

`cd` to the directory and then `make`. You will need `clang` and `ar` installed.

* Static library: `build/usr/lib/libNeoAppleArchive.a`
* CLI tool: `build/usr/bin/neoaa`

# Building on Linux

Tested on Arch Linux, as well as on FreeBSD. `cd` to the directory and then `make`. You will need `clang` and `ar` installed. `gcc` is untested but if you want to build with it instead theoretically you can just specify CC=gcc.

* Static library: `build/usr/lib/libNeoAppleArchive.a`
* CLI tool: `build/usr/bin/neoaa`

# Building on Windows

Tested on Windows 11 Pro. Windows is supported through MSYS2's UCRT64 environment. Install MSYS2/UCRT64, and install the dependencies:

```
pacman -S --needed \
  git \
  make \
  mingw-w64-ucrt-x86_64-gcc \
  mingw-w64-ucrt-x86_64-binutils \
  mingw-w64-ucrt-x86_64-openssl \
  mingw-w64-ucrt-x86_64-zlib
```

Afterwards, clone and `cd` to the directory, and `make CC=gcc`.

* Static library: `build/usr/lib/libNeoAppleArchive.a`
* CLI tool: `build/usr/bin/neoaa.exe`

Note that Windows builds, while tested, are not tested as well as Linux or OS X due to me not daily driving it, so contributions or reporting issues related to Windows are very appreciated.

# CLI Usage

```
Usage: neoaa command <options>

Commands:

 archive: archive the contents of a directory.
 extract: extract files from an archive.
 list: list the contents of an archive.
 wrap: archive a singular file.
 unwrap: extract a singular file from an archive.
 version: display version of neoaa

Options:

 -i: path to the input file or directory.
 -o: path to the output file or directory.
 -a: algorithm for compression, lzfse (default), zlib, lzbitmap, lzma, lzraven, raw (no compression).
 -p: specify path of file in project to unwrap.
 -h: this ;-)

```
