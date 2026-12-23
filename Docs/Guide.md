# How it works

For pictures and step-by-step demos of every algorithm, open `Algorithms.html` in a browser.

Read this with the code open. Everything here is in `Source/CopsCore`, and every
header starts with a short explanation too.

n or V is the number of intersections, E the number of roads.

## 1. Basic structures

| Structure | File | How it works | Cost |
|---|---|---|---|
| Dynamic array | `DynArray.h` | One block of memory. When full, everything moves to a block twice the size | Index O(1), add O(1) amortised |
| Stack | `ArrayStack.h` | The top is the end of an array, so nothing shifts | O(1) |
| Queue | `RingQueue.h` | An array used as a circle: the back wraps round into slots the front has freed | O(1) amortised |
| Binary heap | `BinaryHeap.h` | A tree stored in an array; children of i are 2i+1 and 2i+2; a parent is never larger than its children | Top O(1), push and pop O(log n) |
| Hash table | `HashTable.h` | Each bucket is a linked list. The buckets double when there are more entries than buckets | O(1) average, O(n) worst |
| Union-find | `UnionFind.h` | Each group is a tree, named by its root. The small tree goes under the large one, and paths are shortened | Almost O(1) |
| Merge sort | `MergeSort.h` | Sort each half, then merge by taking the smaller front | O(n log n) always |
| Seeded random | `SeededRandom.h` | SplitMix64: add a constant, then scramble the bits | O(1) |

**Why is adding O(1) if growing copies everything?** Growing a full array copies n
items, but only after at least n/2 cheap adds. Shared out, each add pays a constant amount.
Growing by a fixed number instead of doubling would make it O(n).

**Why merge sort and not quick sort?** It is never O(n^2), and it is stable: equal
roads keep their order, which keeps a seed giving the same city.

## 2. Building the city

`City.cpp` runs these in order.

1. **Poisson disk sampling** (`PoissonDisk.cpp`) places random intersections that
   are never too close. From an existing point, try up to 30 positions one to two
   spacings away, and keep the first that has enough room. The **spatial hash**
   (`SpatialGrid.cpp`) makes the room check O(1): it looks only at the 9 cells
   around the position, not at every point.
2. **Delaunay triangulation** (`Delaunay.cpp`) proposes roads. Add points one by
   one. Remove every triangle whose circle contains the new point, then join the
   outline of the hole to the point. O(n^2).
3. **Kruskal's spanning tree** (`SpanningTree.cpp`) keeps the cheapest roads that
   connect everything. Go from shortest to longest, and keep a road if it joins
   two separate groups. Union-find answers that question. O(E log E).
4. 40% of the left-over short roads are added back. A tree has only one route
   between two places, so without this there would be no choices to make.
5. **Convex hull** (`ConvexHull.cpp`) finds the rim, where the exits go. Walk the
   points from left to right and pop the stack whenever the path turns right.
   O(n log n).

**Why whole-number coordinates?** The circle test multiplies four differences.
With decimals it can round to the wrong answer and break the triangulation. With
whole numbers up to 4096 it is always exact in 64 bits.

**Why is the spanning tree correct if we only give it Delaunay edges?** Every edge
of the cheapest tree is always in the Delaunay triangulation, so nothing is
missed. That cuts the edges to sort from about n^2/2 to about 3n. The test checks
it against Prim's algorithm on all pairs.

## 3. The police turn

`Police.cpp`, function `PlanMinimumCut`.

1. **Dijkstra** (`Dijkstra.cpp`) from the robber gives the time it needs to every
   intersection. One more run that starts from **all cops at once** gives the time
   of the first cop. O(E log V) each.
2. An intersection is in the robber's **safe area** if the robber is strictly
   first. The police may only block the others.
3. **Max-flow** (`MaxFlow.cpp`, `MinimumCut.cpp`) finds the fewest intersections
   that cut the robber off from all exits.
4. **Hungarian algorithm** (`Hungarian.cpp`) gives each roadblock its own cop with
   the least total driving. Pairs where the cop would be late are not allowed.
5. If there are enough cops and all are in time, the city is **sealed**.
   Otherwise the cops wait on the robber's fastest routes to the exits
   (`Intercept`), and spare cops chase.

### See it in the game

Press **T** before any move. The city then shows the steps above with the real
numbers of this turn: both Dijkstra runs spreading out, each max-flow search, the
cut, the table of the Hungarian algorithm, and the plan. Space goes on.

- The police code writes down what it did in `PoliceThinking` (`Police.h`).
  `ThinkingView` only draws that, so what you see is what the police really did.
- A step can appear twice. If the cut closest to the robber fails because a cop
  would be late, the police try the one closest to the exits.
- A yellow route that runs back along a green one is the **twin pipe** at work: it
  takes that part off the earlier route. The text then says that the search moves
  an earlier route.
- Good cities for a demonstration: city 1 at the start (7 steps, too few cops to
  seal it). To see the city sealed, play on and press T again when the text at the
  top left says that it is sealed.

### Max-flow equals min-cut, in short

Imagine water flowing from the robber to the exits, where each intersection lets
only one unit through. If k units get through, they use k separate routes, so at
least k roadblocks are needed. When no more fits, the intersections that are full
and separate what water can still reach from what it cannot are exactly k. So k
is enough too.

**Why split each intersection in two?** Max-flow limits pipes, not nodes. So an
intersection becomes "in" and "out" with a pipe of size 1 between them. Roads get
unlimited size. Then the only pipes that can be cut are intersections.

**What is the twin pipe for?** Pushing flow through a pipe adds room to its twin
going back. A later path can use it to undo a bad earlier choice. Without it the
answer can be too small.

### Two facts worth knowing

**Once the city is sealed, the robber cannot escape.** Each roadblock has a cop
that arrives no later than the robber could. If the robber drives for t, every cop
also gets t closer (or has arrived), and the robber cannot have saved more than t
on the way to any roadblock. So every cop is still in time. This holds only if the
police keep the same plan, which is why `PlanMinimumCut` takes the previous one.

**The robber has a certain escape exactly when an exit is in the safe area.** If a
cop could be first at some point of the robber's fastest route, it could follow
that route and be first at the exit too. So the whole route is safe.

## 4. Playing the police: A* and the minimax robber

You can also play the police, against a computer robber (`RobberSearch.cpp`).

### A*

When you send a car somewhere, A* (`AStar.cpp`) finds its route. It is Dijkstra
with one change: the heap is ordered by time so far **plus a guess of the time
left**, so the search heads for the goal.

- The guess is the straight-line distance times the smallest time per unit of
  length of any road. No route can be faster than that, so the guess never says
  too much (**admissible**), and the route is always the fastest.
- Along any road the guess changes by no more than the road takes
  (**consistent**). So, like Dijkstra, a junction is final when it leaves the heap.
- In the tests A* looks at 16 junctions on average where Dijkstra, stopping at the
  goal, looks at 78. The game shows both numbers for every order.
- Dijkstra is still right for the police plan: there we need the time to **every**
  junction, and A* only helps for one goal.

### The minimax robber

The robber chooses the move with the best score, assuming the police then do what
is worst for it. Then the robber moves again, and so on, a few moves deep.

- **Score at the end:** if an exit is in the robber's safe area it is a sure escape.
  If the police could seal the city it is a sure loss. Otherwise it is the robber's
  best lead over the police at any exit.
- **The police's choices:** they could send every car anywhere, far too many to
  try. So the search gives them three whole plans: keep the current orders, our
  minimum-cut plan, or chase. The first move is always against the real orders,
  which the robber can see.
- **Alpha-beta pruning:** when one police reply already makes a move worse than
  a move the robber has, the other replies need not be looked at. The answer is the
  same as plain minimax. A test checks this, and in it alpha-beta looked at 2,596
  positions where plain minimax looked at 3,800.
- **Iterative deepening:** in the game it searches 1 move deep, then 2, then 3,
  until it reaches the menu setting or 1.5 seconds pass, and keeps the last full
  answer. Good first moves from the shallow search are tried first, which helps
  alpha-beta.
- It runs on its own thread, so the game keeps drawing while it thinks.

**Undo** keeps a copy of the game before every turn on a **stack** (`ArrayStack`):
the newest copy comes off first, which is exactly the order turns are taken back.
`Game::SaveState` and `LoadState` copy only what changes, not the city. In police
mode a second stack holds the orders before each change in the current turn.
A test takes back every turn of many games, then replays the same moves and checks
that it gets the same game again.

The rules of a turn are in one function, `PlayTurn` in `Game.cpp`. The game and
the search both use it, so the robber plans with exactly the real rules.

## 5. Fair cities

`FairCity.cpp` throws away a city if an exit is already safe (too easy), or if the
police can seal it before the first move (impossible), and tries the next seed.
A fair city is not a promise that a perfect player can win. It only means that
neither side has already won.

## 6. What changed from the proposal

- **Only reachable intersections can be blocked.** The proposal gave every
  intersection capacity 1. Then the smallest cut is nearly always the few
  intersections around the robber, which no cop can reach in time.
- **The fallback** uses the robber's fastest routes from the Dijkstra run we
  already have. Roads go both ways, so this gives the same distances as running
  it from the exits.
- The playable city has 100 to 300 intersections. Larger ones are only for timing.

## 7. Proof that it works

**Tests** (`Tests`): each algorithm is compared with a slow version that is
obviously right. Min-cut tries every set of intersections, Hungarian tries every
assignment, Dijkstra is compared with Bellman-Ford, Kruskal with Prim, A* with
Dijkstra, and alpha-beta with plain minimax. Whole games check the two facts above
after every turn.

**Experiment** (`Experiments/Results`): 300 cities per row, about 190
intersections, 8 exits. The "careful" robber looks at where the police can be.
Numbers are how often the police stop it.

| Cops | Chase, any city | Min-cut, any city | Chase, fair city | Min-cut, fair city |
|---|---|---|---|---|
| 2 | 0% | 0% | 0% | 3% |
| 4 | 0% | 10% | 0% | 20% |
| 6 | 0% | 42% | 0% | 62% |
| 8 | 4% | 76% | 2% | 76% |
| 10 | 5% | 89% | 5% | 79% |

In "any city" both police play every city. "Fair" cities leave out the ones that
either side has already won at the start.

The "direct" robber drives to the nearest exit without looking. In fair cities
the min-cut police stop it every time, the chasing police 46% to 70% of the time.

The **minimax robber** (3 moves deep, 100 fair cities per row) is much harder to stop:

| Cops | Careful robber, min-cut police | Minimax robber, min-cut police | Minimax robber, chase |
|---|---|---|---|
| 2 | 3% | 0% | 0% |
| 4 | 20% | 0% | 0% |
| 6 | 62% | 5% | 0% |
| 8 | 76% | 33% | 1% |
| 10 | 79% | 50% | 2% |

The police are good at sealing a city once they can, but a robber that looks ahead
finds the gaps before they close. Making the police look ahead too is the obvious
next step.

**Speed**, average of 10 cities:

| Intersections | Roads | Generate city | Police turn (10 cops) | One Dijkstra |
|---|---|---|---|---|
| 94 | 151 | 0.5 ms | 0.14 ms | 0.005 ms |
| 187 | 317 | 1.1 ms | 0.24 ms | 0.010 ms |
| 459 | 793 | 3.7 ms | 0.63 ms | 0.031 ms |
| 905 | 1579 | 10.5 ms | 1.28 ms | 0.070 ms |
| 1843 | 3235 | 33.8 ms | 2.88 ms | 0.160 ms |
| 2731 | 4804 | 67.7 ms | 4.46 ms | 0.266 ms |
| 4663 | 8244 | 180.6 ms | 8.91 ms | 0.614 ms |

For large cities, doubling the size makes generation three to four times slower. That is the
O(n^2) triangulation. A police turn grows much more slowly.

## 8. Drawing the city

This is the Unreal part, in `Source/CopsAndRobbers`. It only reads the game and
never changes it, so the algorithms run the same without it.

- `CityView` draws the roads, the exits and the three overlays. Safe roads turn
  green, and the arrows on a police route move the way the cop will drive.
- `ThinkingView` draws the steps of the police's thinking, and `CopsHUDThinking`
  writes the text and the cost table.
- `CityScenery` puts buildings along the streets. It walks along each street,
  picks a size and tests the rectangle against every street and building already
  there. If it overlaps, it tries a smaller one, then moves on. Two rectangles
  are apart exactly when a line along one of their sides separates them. Trees are
  scattered using a coarse grid of taken places, so each test is O(1).
- The city number also decides the scenery, so a city always looks the same.
- Thousands of houses, trees and lamps are copies of 23 models. The graphics card
  draws all copies of a model together, which keeps the game fast.
- `Scripts/CreateArt.py` made those models and the materials. Windows, lane
  markings and zebra crossings are computed by the materials, not stored as pictures.
- The sports car comes from Epic Games' vehicle template.

## 9. Questions to expect

- *Why an adjacency list?* 190 intersections have about 320 roads. A matrix would
  have 36,000 cells, nearly all empty, and each step of Dijkstra would scan a
  whole row.
- *Why can Dijkstra start from many places?* Put them all in the heap at the
  start. It is the same as one extra start point joined to each of them.
- *Why are old entries left in the heap?* Our heap cannot change an entry. We add
  a new one and skip the old one when it comes out. The cost stays O(E log V).
- *Why Edmonds-Karp and not something faster?* Each search adds at least one unit,
  and the flow is at most the number of exits, so there are only a few searches.
- *What if two cops are closest to the same roadblock?* The Hungarian algorithm
  looks at all pairs together, so it finds the best total. Sending each cop to its
  nearest roadblock would not.
- *Why not let the police choose each car's move in the search?* With 6 cars and
  about 3 roads each there are 3^6 = 729 combinations every turn. Three whole plans
  keep the search small enough to look several moves ahead.
- *Is the A* guess allowed to be the plain straight-line distance?* Only if no road
  is faster than its length. Road times are rounded lengths, so a road can be half
  a unit faster. Multiplying by the smallest time per length fixes that.
- *Why a stack for undo?* The last turn played is the first one taken back: last
  in, first out. Push and pop are O(1).
- *How do the tests use all processor cores?* Each test runs on its own thread,
  because tests share nothing. The experiment shares its 13,000 games out the
  same way, which cut it from about 8 minutes to under one. The timings still run
  alone, so they are fair.
- *What would you improve?* Faster triangulation by finding the first triangle
  directly, a smarter fallback when the city cannot be sealed, and police that look
  ahead like the robber does.
