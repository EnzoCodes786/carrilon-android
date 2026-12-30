# CARILLON for Android

*Every dusk the bells ring, and the valley forgets who it lost.*

**Created by Aryan Qayum, indie developer.**

The complete game for phones and tablets: all 8 missions, 16 weapons, the bosses, cinematics, voices, music and checkpoints of the PC version, with touch controls.

## Install

**[Download Carillon.apk](https://github.com/EnzoCodes786/carrilon-android/releases/latest/download/Carillon.apk)** (131 MB)

1. Open this page on your phone and tap the download link above.
2. Open the downloaded file and allow "install unknown apps" for the app you opened it with.
3. Or, from a computer with USB debugging on: `adb install -r Carillon.apk`

Needs Android 8.0 or newer, OpenGL ES 3.0 and about 200 MB of storage; 32-bit and 64-bit phones both work. No permissions, no internet, no adverts. 3 GB of memory or more is recommended.

## Controls

| Touch | Does |
|---|---|
| Left side of the screen | Move. The stick appears under the thumb; push it past its rim to run |
| Drag on the right side | Look around |
| Bullet | Fire. Hold it and every weapon keeps firing, single-shot ones too, each at its own rate. Drag while holding to aim |
| Second bullet, on the left | Fire 2: the same trigger for the other hand. It can be hidden |
| Crosshair | Aim down the sights, on and off |
| Double arrow up / arrow down | Jump / crouch, on and off |
| Curved arrow, grenade, knife, lamp | Reload (an empty weapon reloads by itself), throw a grenade, stab, torch |
| USE | Appears near doors, weapons, notes and switches. Hold it for the longer jobs |
| Weapon panel, bottom centre | Tap: weapon wheel, time slows down. Hold: look at the weapon |
| In the wheel | Tap a category, tap it again for its next weapon, tap the middle to equip |
| Lightning | Powers: time slows down, tap one to use it |
| Pause button or Back | Pause menu |

**Your own layout:** Settings > Move the touch controls (also from the pause menu). Drag any button or the movement stick to where you want it, make it smaller or bigger, and turn Fire 2 on or off. Controls that overlap get a red ring. The layout is saved at once; Reset all brings the original back.

Aim assist (Off, Normal, Strong in Settings) slows the view near an enemy, swings the sights onto a close target when you start to aim, follows it, and bends a shot that would just miss. The crosshair turns red on an enemy. It never fires for you.

Leaving the app pauses the game and saves your place, except in a fight: then the last checkpoint counts.

## Difficulty

Every mission is harder than the one before. From mission 1 to 8 enemies take more hits (85 % to 135 % of normal; bosses half that change), hit harder (80 % to 130 %), aim better and notice you sooner. Marksmen shoot sooner, and from mission 5 one more enemy may fire at the same time.

You choose Easy, Normal, Hard or Nightmare when a new game starts and can change it in the pause menu or Settings. Harder levels give more points (Easy 80 %, Hard 130 %, Nightmare 160 %).

## Enemy weapons

| Rank | Early missions | Middle | Late |
|---|---|---|---|
| Infantry | Pistol, submachine gun | Assault rifle, shotgun | Burst rifle, automatic shotgun |
| Squad leader | Submachine gun, rifle | Burst rifle | Marksman rifle |
| Elite | Submachine guns | Silenced SMG, automatic shotgun | Machine gun, automatic shotgun |
| Heavy | Belt-fed machine gun | Rotary gun | Rotary gun |
| Marksman | Sniper rifle | Sniper rifle | Sniper rifle |

Hard and Nightmare move enemies up the list sooner, Easy later. A dying enemy drops the weapon: press USE to take a new one, or walk over one you own for a magazine.

## Points and powers

Kills give points by rank (10 to 35, bosses 250 and 400), with 5 more for a head shot or a silent kill. Name tags and finished missions pay too. Spend them in Powers Shop (main menu, pause menu, after a mission) or straight from the lightning button.

| Power | Points | Does |
|---|---|---|
| Combat Drone | 150 | Flies beside you and shoots enemies for 30 seconds |
| Strike Swarm | 220 | Flying bombs hit up to five enemies in sight |
| Energy Shield | 120 | Takes 80 % of the damage for 12 seconds |
| Bell Time | 140 | Enemies at a third of their speed for 8 seconds |
| Recon Pulse | 60 | Shows enemies through walls for 20 seconds |
| Field Medic | 90 | Full health and armour |

Points and powers are saved at checkpoints. Dying returns both to the last checkpoint.

## Graphics

| Setting | 3D picture | Shadows, light |
|---|---|---|
| Very low | 400 lines | One simple shadow, no effects, quarter-size textures, short shaders for weak phones |
| Low | 540 lines | Simple shadows, small textures |
| Medium | 720 lines | Contact shadows, bloom |
| High | 900 lines | Sharper shadows, light shafts |
| Ultra | 1080 lines | More lights, reflections |

The first start picks Very low, Low or Medium from the phone's graphics chip and memory. When a phone falls below about 49 pictures per second, the game gives up effects and 3D resolution in small steps. If that is not enough, it holds an even 30 per second. Each new mission tries one step better again. Text and buttons always stay sharp.

## Build

Needs the Android SDK with an NDK, build-tools, a platform and CMake (all in Android Studio > SDK Manager) and JDK 11 or newer. No Gradle.

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1            # dist\Carillon.apk
powershell -ExecutionPolicy Bypass -File build.ps1 -DebugApk  # build\Carillon-debug.apk, accepts test options
```

The first build creates `carillon-test.keystore`. Android accepts an update only when it is signed with the same key, so keep that file.

**Before publishing on Google Play:** make your own private key and pass it with `-KeyStore`, `-KeyPass` and `-KeyAlias`; the password of the test key is written in `build.ps1`. Google Play also takes an app bundle (`.aab`), not an APK, for new apps. This script does not make one.

| Folder | Holds |
|---|---|
| `src/` | The game. `Touch.cpp`, `TouchLayout.h` and `Powers.h` are new here; `Game.cpp`, `UIManager.cpp`, `Hud.cpp`, `Renderer.cpp`, `ScanLibrary.cpp` and `SaveSystem.cpp` differ from the PC version |
| `java/` | A small activity: full screen, screen stays on, 60 Hz |
| `raylib/` | raylib 5.5. Changes are marked `CARILLON` |
| `assets/` | Textures as ETC2, models, fonts, OpenGL ES shaders |
| `tools/` | `make_assets.py` converts the PC assets, `make_icon.py` draws the icon, `check_shaders.sh` compiles the shaders |

The source is a copy. A change in the PC game has to be made here as well.

## Testing

```
adb install -r build/Carillon-debug.apk
adb shell am start -S -n com.aryanqayum.carillon/.GameActivity --es args "'--mission 4'"
adb logcat -s raylib
```

`--mission N` starts a mission, `--bot` lets the autopilot play on screen, `--test N --restore` plays a mission without drawing and restores every checkpoint, `--quality 0..4` sets the graphics.
`tools/TwoThumbs.java` presses the stick and the trigger at the same time.

## Licences

- raylib 5.5 by Ramon Santamaria and contributors: zlib licence, `raylib/LICENSE`
- Photo-scanned surfaces and props: Poly Haven, CC0, listed below
- Cinzel and Barlow Condensed: SIL Open Font License 1.1, `assets/fonts/OFL-*.txt`
- android_native_app_glue: The Android Open Source Project, Apache License 2.0

<details><summary>All Poly Haven scans</summary>

| Surface | Source (CC0) | Location |
| --- | --- | --- |
| concrete_wall_006 | [polyhaven.com/a/concrete_wall_006](https://polyhaven.com/a/concrete_wall_006) | `assets/textures/concrete_a.etx`, `concrete_n.etx` |
| concrete_slab_wall_02 | [polyhaven.com/a/concrete_slab_wall_02](https://polyhaven.com/a/concrete_slab_wall_02) | `assets/textures/panel_a.etx`, `panel_n.etx` |
| red_brick_03 | [polyhaven.com/a/red_brick_03](https://polyhaven.com/a/red_brick_03) | `assets/textures/brick_a.etx`, `brick_n.etx` |
| asphalt_02 | [polyhaven.com/a/asphalt_02](https://polyhaven.com/a/asphalt_02) | `assets/textures/asphalt_a.etx`, `asphalt_n.etx` |
| metal_plate_02 | [polyhaven.com/a/metal_plate_02](https://polyhaven.com/a/metal_plate_02) | `assets/textures/metal_a.etx`, `metal_n.etx` |
| rusty_metal_04 | [polyhaven.com/a/rusty_metal_04](https://polyhaven.com/a/rusty_metal_04) | `assets/textures/rust_a.etx`, `rust_n.etx` |
| weathered_brown_planks | [polyhaven.com/a/weathered_brown_planks](https://polyhaven.com/a/weathered_brown_planks) | `assets/textures/wood_a.etx`, `wood_n.etx` |
| forrest_ground_01 | [polyhaven.com/a/forrest_ground_01](https://polyhaven.com/a/forrest_ground_01) | `assets/textures/ground_a.etx`, `ground_n.etx` |
| snow_02 | [polyhaven.com/a/snow_02](https://polyhaven.com/a/snow_02) | `assets/textures/snow_a.etx`, `snow_n.etx` |
| rock_face_03 | [polyhaven.com/a/rock_face_03](https://polyhaven.com/a/rock_face_03) | `assets/textures/rock_a.etx`, `rock_n.etx` |
| long_white_tiles | [polyhaven.com/a/long_white_tiles](https://polyhaven.com/a/long_white_tiles) | `assets/textures/tile_a.etx`, `tile_n.etx` |
| peeling_painted_wall | [polyhaven.com/a/peeling_painted_wall](https://polyhaven.com/a/peeling_painted_wall) | `assets/textures/plaster_a.etx`, `plaster_n.etx` |
| denim_fabric_04 | [polyhaven.com/a/denim_fabric_04](https://polyhaven.com/a/denim_fabric_04) | `assets/textures/cloth_a.etx`, `cloth_n.etx` |
| pavement_03 | [polyhaven.com/a/pavement_03](https://polyhaven.com/a/pavement_03) | `assets/textures/paving_a.etx`, `paving_n.etx` |
| marble_01 | [polyhaven.com/a/marble_01](https://polyhaven.com/a/marble_01) | `assets/textures/marble_a.etx`, `marble_n.etx` |
| walnut_veneer | [polyhaven.com/a/walnut_veneer](https://polyhaven.com/a/walnut_veneer) | `assets/textures/walnut_a.etx`, `walnut_n.etx` |
| brown_leather | [polyhaven.com/a/brown_leather](https://polyhaven.com/a/brown_leather) | `assets/textures/leather_a.etx`, `leather_n.etx` |
| pine_bark | [polyhaven.com/a/pine_bark](https://polyhaven.com/a/pine_bark) | `assets/textures/bark_a.etx`, `bark_n.etx` |
| hessian_230 | [polyhaven.com/a/hessian_230](https://polyhaven.com/a/hessian_230) | `assets/textures/hessian_a.etx`, `hessian_n.etx` |

| Model | Source (CC0) | Location |
| --- | --- | --- |
| service_pistol | [polyhaven.com/a/service_pistol](https://polyhaven.com/a/service_pistol) | `assets/models/service_pistol*` |
| bolt_action_rifle_7_62 | [polyhaven.com/a/bolt_action_rifle_7_62](https://polyhaven.com/a/bolt_action_rifle_7_62) | `assets/models/bolt_action_rifle_7_62*` |
| rock_07 | [polyhaven.com/a/rock_07](https://polyhaven.com/a/rock_07) | `assets/models/rock_07*` |
| rock_09 | [polyhaven.com/a/rock_09](https://polyhaven.com/a/rock_09) | `assets/models/rock_09*` |
| concrete_road_barrier | [polyhaven.com/a/concrete_road_barrier](https://polyhaven.com/a/concrete_road_barrier) | `assets/models/concrete_road_barrier*` |
| Barrel_01 | [polyhaven.com/a/Barrel_01](https://polyhaven.com/a/Barrel_01) | `assets/models/Barrel_01*` |
| barrel_03 | [polyhaven.com/a/barrel_03](https://polyhaven.com/a/barrel_03) | `assets/models/barrel_03*` |
| wooden_crate_01 | [polyhaven.com/a/wooden_crate_01](https://polyhaven.com/a/wooden_crate_01) | `assets/models/wooden_crate_01*` |
| old_military_crate | [polyhaven.com/a/old_military_crate](https://polyhaven.com/a/old_military_crate) | `assets/models/old_military_crate*` |
| ammo_box | [polyhaven.com/a/ammo_box](https://polyhaven.com/a/ammo_box) | `assets/models/ammo_box*` |
| metal_jerrycan_green | [polyhaven.com/a/metal_jerrycan_green](https://polyhaven.com/a/metal_jerrycan_green) | `assets/models/metal_jerrycan_green*` |
| covered_car | [polyhaven.com/a/covered_car](https://polyhaven.com/a/covered_car) | `assets/models/covered_car*` |
| old_tyre | [polyhaven.com/a/old_tyre](https://polyhaven.com/a/old_tyre) | `assets/models/old_tyre*` |
| trashbag | [polyhaven.com/a/trashbag](https://polyhaven.com/a/trashbag) | `assets/models/trashbag*` |
| metal_trash_can | [polyhaven.com/a/metal_trash_can](https://polyhaven.com/a/metal_trash_can) | `assets/models/metal_trash_can*` |
| utility_box_01 | [polyhaven.com/a/utility_box_01](https://polyhaven.com/a/utility_box_01) | `assets/models/utility_box_01*` |
| portable_generator | [polyhaven.com/a/portable_generator](https://polyhaven.com/a/portable_generator) | `assets/models/portable_generator*` |
| tree_stump_01 | [polyhaven.com/a/tree_stump_01](https://polyhaven.com/a/tree_stump_01) | `assets/models/tree_stump_01*` |
| cardboard_box_01 | [polyhaven.com/a/cardboard_box_01](https://polyhaven.com/a/cardboard_box_01) | `assets/models/cardboard_box_01*` |
| exterior_aircon_unit | [polyhaven.com/a/exterior_aircon_unit](https://polyhaven.com/a/exterior_aircon_unit) | `assets/models/exterior_aircon_unit*` |
| fern_02 | [polyhaven.com/a/fern_02](https://polyhaven.com/a/fern_02) | `assets/models/fern_02*` |
| dry_branches_medium_01 | [polyhaven.com/a/dry_branches_medium_01](https://polyhaven.com/a/dry_branches_medium_01) | `assets/models/dry_branches_medium_01*` |
| vintage_radio_transceiver | [polyhaven.com/a/vintage_radio_transceiver](https://polyhaven.com/a/vintage_radio_transceiver) | `assets/models/vintage_radio_transceiver*` |

</details>
