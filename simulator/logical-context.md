# DEFENDER - Firmware Context for GitHub Copilot

## Project Overview
Firmware for a toy robot (similar to a SoccerBot) called **DEFENDER**.  
Hardware: 2 buttons (**BTN A** and **BTN B**), display, speaker, motors.

---

## Button Definitions

| Action     | Description                  |
|------------|------------------------------|
| A short    | BTN A press < threshold      |
| A long     | BTN A press ≥ threshold      |
| B short    | BTN B press < threshold      |
| B long     | BTN B press ≥ threshold      |

---

## State Machine

### States Summary

```
BOOT
 └──> READY / STANDBY
        ├──> SLEEP
        ├──> SETTINGS
        └──> MODE SELECT (SOLO / P2 / P3)
               └──> LEVEL SELECT (LEVEL1 / LEVEL2 / LEVEL3)
                      └──> COUNTDOWN (5,4,3,2,1)
                             └──> START (GOI! / START!)
                                    └──> PLAYING
                                           ├──> END
                                           ├──> FINAL
                                           ├──> HI SCORE
                                           └──> VOID
                                                  ├──> WINNER
                                                  └──> LOSER
                                                         └──> READY / STANDBY
```

---

### 1. `BOOT`
- Displays the word **"DFND"** scrolling across the screen
- Text then centers and **blinks 3 times**
- Auto-transitions to → `READY / STANDBY`

---

### 2. `READY / STANDBY`
- Displays **"READY"**
- Slow blink. Timeout: 30s → `SLEEP`

| Input    | Action                        | Next State         |
|----------|-------------------------------|--------------------|
| A short  | Cycle mode: SOLO → P2 → P3   | `MODE SELECT`      |
| A long   | *(no function)*               | —                  |
| B short  | Confirm selected mode         | `LEVEL SELECT`     |
| B long   | Open settings menu            | `SETTINGS`         |

---

### 3. `SLEEP`
- Displays **"ZZZ"** animation
- Low power mode

| Input    | Action   | Next State         |
|----------|----------|--------------------|
| A short  | Wake up  | `READY / STANDBY`  |

---

### 4. `MODE SELECT`
Cycles through: **SOLO → P2 → P3**

| Input    | Action                        | Next State         |
|----------|-------------------------------|--------------------|
| A short  | Cycle: SOLO → P2 → P3        | `MODE SELECT`      |
| A long   | *(no function)*               | —                  |
| B short  | Confirm selected mode         | `LEVEL SELECT`     |
| B long   | Go to settings                | `SETTINGS`         |

---

### 5. `LEVEL SELECT`
- Displays **"L1"** scrolling, cycles through LEVEL1 / LEVEL2 / LEVEL3

| Input    | Action                             | Next State         |
|----------|------------------------------------|--------------------|
| A short  | Cycle: LEVEL1 → LEVEL2 → LEVEL3   | `LEVEL SELECT`     |
| A long   | Back to start menu                 | `READY / STANDBY`  |
| B short  | Confirm selected level             | `COUNTDOWN`        |
| B long   | *(no function)*                    | —                  |

---

### 6. `COUNTDOWN`
- Displays animated countdown: **5 → 4 → 3 → 2 → 1**
- Auto-transitions to → `START`

---

### 7. `START`
- Displays **"GOI!"** then **"START!"** flash animation
- Displays selected mode/level info
- Auto-transitions to → `PLAYING`

---

### 8. `PLAYING`
- Active gameplay state
- Display shows: score, time, hits (`HIT!`), ball search (`SRCH`), blocked (`BLOK`)
- score: `+3BS` / `±0BS`
- `vidoes = 0` → `VOID`
- `low` → `WAIT`

| Input    | Action                        | Next State         |
|----------|-------------------------------|--------------------|
| A short  | Stop / End game               | `END`              |
| A long   | *(no function)*               | —                  |
| B short  | Stop / End game               | `END`              |
| B long   | Sleep                         | `SLEEP`            |

---

### 9. Game End States

#### `END`
- Game stopped manually
- Auto → `READY / STANDBY`

#### `FINAL`
- Normal game over (time expired)
- Shows final score

#### `HI SCORE`
- New high score achieved
- Shows `HI SCR`

#### `VOID`
- Game voided (e.g., 0 shots)
- Shows **"VOID"** (highlighted/red)

---

### 10. Result States

#### `WINNER`
- Displays **"WIN!"**
- Auto → `READY / STANDBY`

#### `LOSER`
- Displays **"LOSE"**
- Auto → `READY / STANDBY`

---

### 11. `SETTINGS`
- Accessed from `READY / STANDBY` via **B long**
- Displays **"SET"**

| Input    | Action                          | Next State         |
|----------|---------------------------------|--------------------|
| A short  | Cycle options within submenu    | —                  |
| A long   | Back to start menu              | `READY / STANDBY`  |
| B short  | Confirm selection               | —                  |
| B long   | *(no function)*                 | —                  |

#### Submenu: `SOUND`
Cycles: **MUTE → VOL 25 → VOL 50 → VOL 75 → VOL 100**

#### Submenu: `SURFACE / FLOOR`
Cycles: **HARD → CARPET**

#### Submenu: `CLR HI` (Clear High Score)
- Shows **"CLR?"**
- B short → **DELETE** → confirm → **CLEAR!**
- Clears stored high score memory

---

## Display Elements Reference

| Label    | Meaning                        |
|----------|--------------------------------|
| `DFND`   | DEFENDER (boot logo)           |
| `READY`  | Standby state                  |
| `SOLO`   | Single player mode             |
| `P2`     | 2 player mode                  |
| `P3`     | 3 player mode                  |
| `L1/L2/L3` | Level 1 / 2 / 3             |
| `GOI!`   | Go! (game start flash)         |
| `HIT!`   | Successful hit event           |
| `SRCH`   | Searching for ball             |
| `BLOK`   | Shot blocked                   |
| `VOID`   | Game voided                    |
| `WIN!`   | Winner result                  |
| `LOSE`   | Loser result                   |
| `ZZZ`    | Sleep state animation          |
| `SET`    | Settings menu                  |

---

## Notes for Copilot

- State transitions are driven by **button events** and **timeouts**
- All states should be implemented as an **enum** or **state machine pattern**
- Button debounce and long-press detection required
- Sound effects should respect the `SOUND` setting (MUTE / VOL levels)
- Motor behavior varies based on `FLOOR` setting (HARD / CARPET)
- High score persisted in non-volatile memory (clearable via `CLR HI`)

---

### 11. `SETTINGS`
- Accessed from `READY / STANDBY` via **B long**
- Displays **"SET"**
- Navigation cycles through 3 submenus: **SOUND → SURFACE → CLR HI**

| Input    | Action                              | Next State         |
|----------|-------------------------------------|--------------------|
| A short  | Cycle submenu: SOUND→SURFACE→CLR HI | `SETTINGS`         |
| A long   | Back to start menu                  | `READY / STANDBY`  |
| B short  | Enter selected submenu              | (submenu below)    |
| B long   | *(no function)*                     | —                  |

---

#### Submenu: `SOUND`
- Displays **"SOUND"**
- Cycles through volume levels

| Input    | Action                                          |
|----------|-------------------------------------------------|
| A short  | Cycle: MUTE → VOL 25 → VOL 50 → VOL 75 → VOL 100 |
| A long   | Back to `READY / STANDBY`                       |
| B short  | Confirm & save selection → back to `SETTINGS`   |

---

#### Submenu: `SURFACE` (FLOOR)
- Displays **"FLOOR"**
- Adjusts motor power based on surface type

| Input    | Action                                   |
|----------|------------------------------------------|
| A short  | Cycle: HARD → CARPET                     |
| A long   | Back to `READY / STANDBY`                |
| B short  | Confirm & save selection → back to `SETTINGS` |

---

#### Submenu: `CLR HI` (Clear High Score)
- Displays **"CLR?"**
- Two-step confirmation to avoid accidental deletion

| Input    | Action                                            |
|----------|---------------------------------------------------|
| A short  | *(no function / cancel)*                          |
| A long   | Back to `READY / STANDBY`                         |
| B short  | First press → shows **"DELETE"** (confirm prompt) |
| B short  | Second press → executes **"CLEAR!"**, clears high score memory → back to `SETTINGS` |