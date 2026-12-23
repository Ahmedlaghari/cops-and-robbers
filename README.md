# Cops and Robbers on a Generated City

A turn-based chase game for our Data Structures and Algorithms project. You rob
the bank and drive for a highway exit. Each turn the police work out the fewest
intersections that cut you off from every exit, and send cops to block them.

## Run it

| What | How |
|---|---|
| Play | Double-click `PlayGame.bat` |
| Open in the Unreal editor | Double-click `CopsAndRobbers.uproject`, then press Play |
| Tests (no Unreal needed, about 1 second) | `powershell -ExecutionPolicy Bypass -File RunTests.ps1` |
| Experiment (under a minute) | `powershell -ExecutionPolicy Bypass -File RunExperiment.ps1` |

Needs Unreal Engine 5.8 in `C:\UE_5.8` and the Visual Studio 2022 C++ tools with
the .NET Framework 4.8 SDK. If Unreal is somewhere else, change the path in
`PlayGame.bat`.

The sports car model belongs to Epic Games, so it is not in this repository. Copy it
from your own Unreal installation once, or the cars will be invisible:

```powershell
New-Item -ItemType Directory -Force Content\Vehicles
Copy-Item -Recurse C:\UE_5.8\Templates\TemplateResources\Standard\Vehicles\Content\SportsCar Content\Vehicles\SportsCar
```

## Rules

- Each turn you drive to a neighbouring intersection. Every cop drives for
  exactly as long as that road takes you, at the same speed.
- You see the police plan before you move.
- You are caught if you meet a cop on a road, or a cop is already at the
  intersection when you arrive. A tie goes to the police.
- You are surrounded if a cop is standing on every way out.
- You win by reaching an exit. After 200 turns the police win.

## Two ways to play

Choose in the menu, on the first row.

- **The robber.** You drive, and the police are our minimum-cut AI (or the simple chase).
- **The police.** You give every police car its orders, and the robber is the computer.
  It thinks ahead with minimax and alpha-beta pruning. The menu sets how many moves
  ahead it looks, from 1 to 5.

The rules are the same both ways. The robber always sees the police orders before it moves.

## Controls

When you play the robber:

| Key | What it does |
|---|---|
| Click a white ring | Drive there |
| T | Show how the police made their plan, one algorithm at a time. Space goes on, Backspace goes back, T closes it |
| 1, 2, 3 | Show or hide the safe area, the planned roadblocks, and where each cop goes |
| W A S D or arrows, Q and E, mouse wheel | Move, turn and zoom the view |
| F, C | Go close to your car, or show the whole city |
| H | Show the fastest route to the exit where you are furthest ahead, found with A* |
| U or Ctrl+Z | Undo your last move, even after the game has ended |
| R, N, M | Same city again, next city, menu |

When you play the police:

| Key | What it does |
|---|---|
| Click a police car, then a junction | Send that car there. A* finds the route |
| Tab, X | Pick the next car, or stop the picked car |
| H | Let our minimum-cut AI give every car its orders |
| Enter or Space | End your turn. The robber thinks, then moves |
| U or Ctrl+Z | Undo your last order. With no orders to undo, undo the last turn. While the robber thinks, undo the end of your turn |
| 1, 2, 3 | Show or hide where the robber is first, where it can go next, and where each car goes |
| W A S D, Q and E, mouse wheel, F, C, R, N, M | As above. F goes to the robber |

Each finished game is saved in `Saved/GameLogs`.

## Where things are

| Folder | Contents |
|---|---|
| `Source/CopsCore` | All data structures, algorithms and game rules. Plain C++17, no Unreal and no STL containers |
| `Source/CopsAndRobbers` | Unreal only: drawing, camera, input and text |
| `Tests` | Tests that compare our code with brute force or the standard library |
| `Experiments` | Min-cut police against a simple chaser, three kinds of robber, and timings |
| `Scripts` | `CreateArt.py` makes the models and materials in `Content/City`. Only needed to change how they look |
| `Content/Vehicles` | The sports car, from the vehicle template that comes with Unreal Engine. Not in the repository, see "Run it" |
| `Docs/AlgorithmList.md` | Every algorithm and data structure, and the file and line where each is used |
| `Docs/Guide.md` | How every part works, and questions to expect |
| `Docs/Algorithms.html` | Every algorithm explained in depth, with demos you can step through. Open it in a browser |

## Launch options for development

`-CopsSeed=3 -CopsSize=200 -CopsCount=6` choose the city. `-CopsMoves=5` lets a
scripted robber play five turns. `-CopsZoom=9000 -CopsTurn=70` starts close to the
car, with the view turned. `-CopsThink=3.4` shows step 3 of the police's thinking,
40% drawn (`3` is all of it). `-CopsShot="C:/shot.png" -CopsShotDelay=10`
saves a screenshot and quits. `-CopsPolice -CopsDepth=3` starts as the police, with the robber looking 3 moves ahead. `-CopsHint` shows the A* hint.

## Acknowledgement

We used an AI tool (Claude) to help plan this project and to write code, tests,
documentation and 3D models. We asked, and this is allowed. The sports car model is
from Epic Games' vehicle template.
