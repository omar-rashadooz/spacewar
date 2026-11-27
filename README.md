<p align="center">
  <img src="docs/banner.png" alt="SpaceWar" width="100%">
</p>

<p align="center">
  <img alt="Language" src="https://img.shields.io/badge/language-C99-00599C?logo=c&logoColor=white">
  <img alt="raylib" src="https://img.shields.io/badge/built%20with-raylib-black">
  <img alt="Single file" src="https://img.shields.io/badge/source-single%20file-brightgreen">
  <img alt="Platforms" src="https://img.shields.io/badge/platform-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey">
  <img alt="License" src="https://img.shields.io/badge/license-MIT-blue">
</p>

<img src="docs/logo.png" alt="SpaceWar logo" width="150" align="right">

**SpaceWar** is a fast arcade space shooter in the spirit of *Space Invaders* and *Chicken Invaders*, written in plain **C** with [raylib](https://www.raylib.com/).

The entire game lives in **one file** - [`spacewar.c`](spacewar.c). There are no images, sounds or assets to download: every ship, enemy, boss, explosion and UI element is drawn from code. Clone it, compile it with one command, and play.

- Waves of enemies in **5 different designs**, with a **boss every 5 rounds**
- A **reward** to pick at the end of every round
- **5 ships** to buy and upgrade in the hangar
- **Pilot profiles** with a **rank system** (Bronze to Diamond) and per-pilot save files
- Particles, glow, screen shake, parallax stars and nebula - all procedural

<p align="center">
  <img src="docs/gameplay.gif" alt="Gameplay" width="640">
</p>

## Table of contents

- [Quick start](#quick-start)
- [Controls](#controls)
- [How the game works](#how-the-game-works)
- [Ships and upgrades](#ships-and-upgrades)
- [Ranks](#ranks)
- [Save files](#save-files)
- [Screenshots](#screenshots)
- [Installing raylib](#installing-raylib)
- [Project layout](#project-layout)
- [Roadmap](#roadmap)
- [License](#license)

## Quick start

```bash
git clone https://github.com/omar-rashadooz/SpaceWar.git
cd SpaceWar
gcc spacewar.c -o spacewar -lraylib -lm
./spacewar
```

You only need a C compiler and raylib. If `-lraylib` is not found, see [Installing raylib](#installing-raylib).

## Controls

| Where | Key | Action |
|---|---|---|
| In game | `A` `D` or `Left` `Right` | Move the ship |
| In game | `Space` | Fire (hold to keep shooting) |
| In game | `P` | Pause / resume |
| Reward screen | `1` `2` `3` or mouse click | Pick a reward |
| Pause | `P` or `Esc` | Resume |
| Pause | `Q` | Quit to menu (progress is saved) |
| Main menu | `Enter` | Start a run |
| Main menu | `H` | Open the hangar |
| Main menu | `N` | Change pilot |
| Main menu | `Esc` | Quit |
| Hangar | `Left` `Right` | Browse ships |
| Hangar | `Enter` | Buy / equip the selected ship |
| Hangar | `U` | Upgrade the selected ship |
| Hangar | `Esc` | Back |
| Game over | `R` / `M` / `H` | Play again / menu / hangar |

## How the game works

**Rounds.** Each round is a formation of 5 rows x 8 enemies that sweeps left and right and steps down every time it touches the screen edge. Enemies shoot back. If one reaches your ship's line, the run is over. Every round is faster and more aggressive than the last.

**Enemies.** Each row is a different enemy type; tougher ones take more hits and are worth more points.

<p align="center"><img src="docs/enemies.png" alt="Enemy types" width="720"></p>

| Enemy | HP | Points |
|---|---|---|
| Chick | 1 | 10 |
| Bat | 1 | 20 |
| Crystal | 2 | 30 |
| UFO | 2 | 40 |
| Spike Mine | 3 | 50 |

**Bosses.** Every 5th round is a boss fight. The boss fires fans of shots, tracks you with its eyes, and enrages below half health (more bullets, faster fire). Each new boss has more HP than the last. Defeating one gives a +500 bonus.

<p align="center"><img src="docs/boss.png" alt="Boss fight" width="560"></p>

**Rewards.** After every round you choose **one of three** random rewards:

| Reward | Effect |
|---|---|
| Extra life | +1 life (max 5) |
| Rapid fire | 20% shorter delay between shots |
| Multi shot | +1 gun (max 4) |
| Shield | Absorbs the next hit |
| Engine boost | Move faster |
| Score bonus | +300 points |

Clearing a round also gives `round x 100` bonus points.

<p align="center"><img src="docs/reward.png" alt="Reward screen" width="560"></p>

**Coins.** Every run earns coins (`score / 4`). They are banked after each round, on game over, and when you quit, so you never lose them. Spend them in the hangar.

## Ships and upgrades

Five ships with different handling. Buy them with coins and upgrade each one up to **level 5**.

<p align="center"><img src="docs/ships.png" alt="Ships" width="720"></p>

| Ship | Price | Speed | Fire rate | Guns | Lives | Special |
|---|---:|---:|---:|---:|---:|---|
| Falcon | free | 400 | 4.0/s | 1 | 3 | Balanced starter |
| Viper | 1,000 | 480 | 4.5/s | 1 | 3 | Fast interceptor |
| Titan | 3,000 | 350 | 3.6/s | 2 | 4 | Twin cannons, tanky |
| Phantom | 7,000 | 450 | 5.6/s | 2 | 3 | Starts every run shielded |
| Nova | 15,000 | 480 | 6.7/s | 3 | 4 | Starts shielded, triple gun |

**Upgrades** (each level): +6% speed and 7% shorter delay between shots. Level 3 adds **+1 life**, level 5 gives **2x bullet damage**. The cost to upgrade from level `L` is `(200 + 150 x ship index) x L` coins, where Falcon is index 0 and Nova is index 4.

<p align="center"><img src="docs/hangar.png" alt="Hangar" width="560"></p>

## Ranks

Your rank is based on your **lifetime score** across all runs, so every game moves you forward.

<p align="center"><img src="docs/ranks.png" alt="Ranks" width="720"></p>

| Rank | Lifetime score |
|---|---:|
| Bronze | 0 |
| Silver | 5,000 |
| Gold | 15,000 |
| Platinum | 40,000 |
| Diamond | 100,000 |

You will see a progress bar toward the next rank on the main menu and on the game-over screen, plus a **RANK UP** banner when you reach a new one.

<p align="center"><img src="docs/gameover.png" alt="Game over with rank up" width="560"></p>

## Save files

On first launch you type a pilot name. Each pilot gets a plain-text save file next to the executable, named `save_<name>.txt`. Typing an existing name loads that pilot's progress.

```text
name Omar
rank SILVER
coins 6200
total_score 8450
best_score 3120
best_round 7
runs 14
bosses_defeated 1
selected_ship 3
owned 1 1 0 1 0
levels 3 2 1 2 1
```

The file is saved after every round, on game over, when you quit to the menu, and when you close the window mid-run. It is easy to read, back up, or share with a friend.

## Screenshots

<table>
  <tr>
    <td><img src="docs/name.png" alt="Pilot name"></td>
    <td><img src="docs/title.png" alt="Main menu"></td>
  </tr>
  <tr>
    <td><img src="docs/play.png" alt="Gameplay"></td>
    <td><img src="docs/pause.png" alt="Pause"></td>
  </tr>
</table>

## Installing raylib

SpaceWar is developed on **Linux Mint**. raylib is cross-platform, so macOS and Windows work too.

<details>
<summary><b>Linux (Mint / Ubuntu / Debian) - build from source</b></summary>

Some releases do not ship a raylib package, so build it once:

```bash
sudo apt install build-essential git cmake libasound2-dev libx11-dev libxrandr-dev \
  libxi-dev libgl1-mesa-dev libglu1-mesa-dev libxcursor-dev libxinerama-dev

git clone --depth 1 https://github.com/raysan5/raylib.git
cd raylib && mkdir build && cd build
cmake -DBUILD_SHARED_LIBS=ON ..
make -j4
sudo make install
sudo ldconfig
```

Then build the game: `gcc spacewar.c -o spacewar -lraylib -lm`
</details>

<details>
<summary><b>Arch / Fedora</b></summary>

```bash
sudo pacman -S raylib          # Arch
sudo dnf install raylib-devel  # Fedora
```
</details>

<details>
<summary><b>macOS</b></summary>

```bash
brew install raylib
gcc spacewar.c -o spacewar $(pkg-config --cflags --libs raylib)
```
</details>

<details>
<summary><b>Windows (MSYS2)</b></summary>

In an MSYS2 UCRT64 shell:

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-raylib
gcc spacewar.c -o spacewar.exe -lraylib -lopengl32 -lgdi32 -lwinmm
```
</details>

## Project layout

```text
SpaceWar/
|-- spacewar.c      # the whole game (single file, C99, ~1,500 lines)
|-- docs/           # logo, banner, screenshots and GIF used by this README
|-- LICENSE
`-- README.md
```

Inside `spacewar.c` the code is organized in sections: data tables, helpers, ranks, save/load, particles, background, ship/enemy/boss drawing, game setup, rewards, gameplay update, screens, and `main`.

## Roadmap

- Sound effects and music
- Gamepad support
- More boss types and enemy formations
- Settings menu (resolution, volume, key bindings)
- Splitting the code into modules once it outgrows a single file

## License

Released under the [MIT License](LICENSE).

---

<details>
<summary><b>نبذة بالعربية</b></summary>

**SpaceWar** لعبة فضاء سريعة بأسلوب Space Invaders / Chicken Invaders، مكتوبة بلغة **C** باستخدام مكتبة **raylib**، وكل اللعبة في **ملف واحد** هو `spacewar.c`، بدون أي صور أو أصوات خارجية.

- موجات أعداء بـ 5 أشكال مختلفة، و**Boss** كل 5 مراحل.
- جائزة تختارها من 3 في نهاية كل مرحلة.
- 5 سفن تشتريها وتطوّرها بالعملات في الهنغر.
- ملف حفظ لكل لاعب، ونظام رتب من Bronze إلى Diamond.

**التشغيل:**

```bash
gcc spacewar.c -o spacewar -lraylib -lm
./spacewar
```

للتحكم: الأسهم أو `A` `D` للحركة، `Space` للإطلاق، `P` للإيقاف المؤقت.
</details>
