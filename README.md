# duckduckplay

A terminal-based music player for Windows with playlist management, karaoke (KTV) mode, play history tracking, and rich ANSI color UI. Built with C++ and SFML.

## Requirements

- **Windows** (uses Win32 console APIs)
- **MinGW g++** with C++11 support
- **SFML 2.x** (Audio + System modules)

All runtime DLLs are included in the project root:
`sfml-audio-2.dll`, `sfml-system-2.dll`, `openal32.dll`, `libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll`

## Build

```powershell
g++ duckduckplay.cpp -o duckduckplay.exe -I<path\to\SFML\include> -L<path\to\SFML\lib> -lsfml-audio -lsfml-system
```

Replace `<path\to\SFML\include>` and `<path\to\SFML\lib>` with your SFML installation paths.

## Run

```powershell
.\duckduckplay.exe
```

A pre-built `duckduckplay.exe` is already included — run it directly if you have the DLLs.

## Project Structure

```
duckduckplay/
├── duckduckplay.cpp     # Main source code
├── duckduckplay.exe     # Pre-built executable
├── data/
│   ├── playlist.csv     # Song library (auto-created)
│   └── history.csv      # Play history (auto-created)
├── music/               # MP3 files
├── lyrics/              # KTV lyric CSV files
└── archive/             # Older version
```

## Controls

| Key | Action |
|---|---|
| UP / DOWN | Browse song list |
| LEFT / RIGHT | Seek -10s / +10s |
| ENTER | Play selected song |
| SPACE | Pause / Resume |
| S | Stop |
| N | Next song |
| B | Previous song |
| R | Random song |
| H | Shuffle library |
| A | Add new song |
| 7 | Delete selected song |
| F | Search |
| O | Sort menu |
| P | Playlist manager |
| K | KTV / karaoke mode |
| W | Wrapped (play history stats) |
| Q / ESC | Quit |

## Adding KTV (Karaoke) Songs

1. Create a lyrics CSV in `lyrics/` with format: `Verse,StartTime(MM:SS),EndTime(MM:SS or END)`
2. Add an entry to the `ktvLibrary[]` array in `duckduckplay.cpp`
3. Recompile

## License

Not specified.
