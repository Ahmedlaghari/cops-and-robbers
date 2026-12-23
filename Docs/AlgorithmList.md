# Every Algorithm and Data Structure, and Where It Is Used

All of these live in `Source/CopsCore`, which is plain C++17 with no Unreal and no
standard-library containers. The Unreal module (`Source/CopsAndRobbers`) only calls them.
Line numbers are where the function starts.

## 1. Algorithms in the game

### Building the city (runs once per new city)

The order is in `GenerateCity`, `Source/CopsCore/Private/City.cpp:66`.

| # | Algorithm | Implemented in | Used where, and why | Cost |
|---|---|---|---|---|
| 1 | **Poisson disk sampling** (Bridson) | `Source/CopsCore/Private/PoissonDisk.cpp:38` | `City.cpp` step 1: places the intersections at random but never too close together | O(n) average |
| 2 | **Delaunay triangulation** (Bowyer-Watson) | `Source/CopsCore/Private/Delaunay.cpp:7` | `City.cpp` step 2: joins nearby intersections into triangles. Their edges are the possible roads, and none of them cross | O(n²) |
| 3 | Unique edges with a hash table | `Source/CopsCore/Private/Delaunay.cpp:69` | Turns the triangles into a list of edges, each edge once | O(n) average |
| 4 | **Kruskal's minimum spanning tree** | `Source/CopsCore/Private/SpanningTree.cpp:8` | `City.cpp` step 2: the shortest set of roads that still connects every intersection. Some of the leftover roads are added back afterwards to make loops | O(E log E) |
| 5 | **Union-Find** (union by size, path halving) | `Source/CopsCore/Public/UnionFind.h` | Inside Kruskal, to tell whether a road would join two separate groups | almost O(1) per operation |
| 6 | **Merge sort** (stable) | `Source/CopsCore/Public/MergeSort.h:43` | Sorts the roads by length for Kruskal (`SpanningTree.cpp:21`) and the points left to right for the convex hull (`ConvexHull.cpp:19`) | O(n log n) |
| 7 | **Convex hull** (Andrew's monotone chain) | `Source/CopsCore/Private/ConvexHull.cpp:8` | `City.cpp` step 4: the outline of the city. The exits are chosen from its corners | O(n log n) |
| 8 | **Farthest-point selection** (greedy) | `Source/CopsCore/Private/City.cpp:15` | Chooses exits that are spread out around the outline: each new exit is the corner farthest from the exits already chosen | O(exits × corners²) |
| 9 | Random pick without repeats (swap-remove) | `Source/CopsCore/Private/City.cpp:44` | Chooses where the cops start, away from the bank | O(n) |
| 10 | **Spatial hashing** (grid cells in a hash table) | `Source/CopsCore/Private/SpatialGrid.cpp:25` and `:49` | Poisson disk uses it to check "is any point too close?" quickly. The game uses it to find the junction under the mouse (`Source/CopsAndRobbers/CopsGameMode.cpp:167` and `:315`) | O(1) average per query |
| 11 | Geometry tests: orientation (cross product) and in-circle (determinant), exact integers | `Source/CopsCore/Public/Geometry.h:28` and `:36` | Orientation is used by the convex hull. In-circle is used by Delaunay | O(1) |
| 12 | **SplitMix64** random numbers and bit mixing | `Source/CopsCore/Public/SeededRandom.h`, `Source/CopsCore/Public/BitMix.h:10` | Every random choice, so the same seed always gives the same city. The bit mixer is also the hash function of the hash table. The scenery uses it too (`Source/CopsAndRobbers/CityScenery.cpp:43`) | O(1) |
| 13 | Rejection sampling (fair city) | `Source/CopsCore/Private/FairCity.cpp:23` | Tries seeds until the city is neither too easy nor impossible. Called when a game starts (`Source/CopsAndRobbers/CopsGameMode.cpp:70`) | one police plan per try |

### The police AI (runs every turn)

The main function is `PlanMinimumCut`, `Source/CopsCore/Private/Police.cpp:170`, called from `Game::MakePlan`, `Source/CopsCore/Private/Game.cpp:125`.

| # | Algorithm | Implemented in | Used where, and why | Cost |
|---|---|---|---|---|
| 14 | **Dijkstra's shortest paths** with a binary heap, from many starts at once | `Source/CopsCore/Private/Dijkstra.cpp:25` | `Police.cpp:37`: when the robber can reach each junction. `Police.cpp:48`: when the first cop can, with all cops as starts in one run. `Police.cpp:46`: each cop on its own, for the Hungarian costs. Also the Direct and Careful robbers (`Source/CopsCore/Private/ScriptedRobber.cpp:27`) | O(E log V) |
| 15 | Route rebuilding (follow "previous" links, reverse with a stack) | `Source/CopsCore/Private/Dijkstra.cpp:8` | The route each cop drives, and the robber's likely routes | O(route length) |
| 16 | **Max-flow** (Edmonds-Karp: BFS for each augmenting path) | `Source/CopsCore/Private/MaxFlow.cpp:21` | Inside the minimum cut. It counts how many separate routes go from the robber to the exits | O(flow × E) |
| 17 | **Breadth-first search** | `Source/CopsCore/Private/MaxFlow.cpp:30`, `:76`, `:98` | Finds each augmenting path, then the two sides of the cut after the flow is done | O(V + E) |
| 18 | **Minimum vertex cut** (max-flow = min-cut, each junction split into an "in" and "out" node) | `Source/CopsCore/Private/MinimumCut.cpp:36` | `Police.cpp:193`: the fewest junctions the police must block so that no route reaches an exit | one max-flow |
| 19 | **Hungarian algorithm** (assignment with prices) | `Source/CopsCore/Private/Hungarian.cpp:7` | `Police.cpp:58` (`SendCopsTo`): decides which cop goes to which roadblock, with the least total driving, and only where the cop arrives first | O(rows² × columns) |
| 20 | Greedy interception (fallback) | `Source/CopsCore/Private/Police.cpp:104` | When the cut is too big for the cops: block the robber's fastest route to each exit, nearest exit first | a few Hungarian runs |
| 21 | Simple chase (the AI we compare with) | `Source/CopsCore/Private/Police.cpp:235` | The "simple chase" option in the menu, and the experiments | 3 Dijkstra runs |

### Playing as the police, and the computer robber

| # | Algorithm | Implemented in | Used where, and why | Cost |
|---|---|---|---|---|
| 22 | **A\* search** (straight-line guess that never over-estimates) | `Source/CopsCore/Private/AStar.cpp:33` | Routes for the cars you give orders to (`Game::SetCopTarget`, `Source/CopsCore/Private/Game.cpp:143`, and `PlanFromOrders`, `Police.cpp:245`). The H hint for the robber (`Source/CopsAndRobbers/CopsGameMode.cpp:298`). Compared with plain Dijkstra on screen (`Source/CopsAndRobbers/CopsGameMode.cpp:138`) | usually far fewer junctions than Dijkstra |
| 23 | **Minimax** | `Source/CopsCore/Private/RobberSearch.cpp:58` (robber) and `:130` (police) | The computer robber when you play the police. Run on a background thread from `Source/CopsAndRobbers/CopsGameMode.cpp:216` | O(b^d) |
| 24 | **Alpha-beta pruning** | same functions | Skips moves that cannot change the answer. Same result as minimax, fewer positions | O(b^(d/2)) at best |
| 25 | **Iterative deepening** | `Source/CopsCore/Private/RobberSearch.cpp:27` | Looks 1, 2, 3… moves ahead until the time limit, keeping the last finished answer | |
| 26 | Move ordering with **insertion sort** | `Source/CopsCore/Private/RobberSearch.cpp:65` | Tries the most promising moves first, so alpha-beta cuts more | O(k²), k ≤ 6 roads |
| 27 | Evaluation function | `Source/CopsCore/Private/RobberSearch.cpp:176` | Scores a position when the search stops: the robber's best lead over the police at any exit | O(exits), using times the plan already has |
| 28 | Scripted robbers (Direct, Careful) | `Source/CopsCore/Private/ScriptedRobber.cpp:27` | The experiments and tests, and the `-CopsMoves` launch option (`Source/CopsAndRobbers/CopsGameMode.cpp:434`) | Dijkstra per possible move |

### Game rules

| # | Algorithm | Implemented in | Used where, and why |
|---|---|---|---|
| 29 | Turn simulation (each cop drives for exactly the robber's time) | `Source/CopsCore/Private/Game.cpp:55` | Every turn, and inside the robber's search, so both follow the same rules |
| 30 | **BFS** that cannot pass a standing cop | `Source/CopsCore/Private/Game.cpp:75` | Checks whether the robber is surrounded |
| 32 | **DFS** that cannot pass a roadblock | `Source/CopsAndRobbers/ThinkingView.cpp` (`DrawCut`) | The T view: shows what the robber can still reach once the cut is in place |
| 31 | Undo with a **stack** of saved states | `Game::SaveState` / `LoadState`, used at `Source/CopsAndRobbers/CopsGameMode.cpp:366` and `:264` | U or Ctrl+Z takes back a turn or an order |

## 2. Data structures

Each structure has its own file in `Source/CopsCore/Public/`, written by us. None of them uses
`std::vector`, `std::queue` or any other standard-library container.

| Structure | File | Replaces | Used by |
|---|---|---|---|
| Dynamic array (doubles when full) | `DynArray.h` | `std::vector` | Everything |
| Stack | `ArrayStack.h` | `std::stack` | Route rebuilding (Dijkstra, max-flow), convex hull, undo history in the game, the DFS in the T view |
| Queue (circular buffer) | `RingQueue.h` | `std::queue` / `std::deque` | Every BFS: max-flow, the two sides of the cut, the surrounded check |
| Binary heap (priority queue) | `BinaryHeap.h` | `std::priority_queue` | Dijkstra, A* |
| Hash table (chaining with linked lists) | `HashTable.h` | `std::unordered_map` | Spatial grid cells, unique Delaunay edges |
| Hash set | `HashSet.h` | `std::set` / `std::unordered_set` | The tests' brute-force checks |
| Text buffer | `TextBuffer.h` | `std::string` | Test messages, file names in the experiment |
| Union-Find (disjoint sets) | `UnionFind.h` | — | Kruskal |
| Graph (adjacency list) | `Graph.h` | — | The road network |
| Flow network (paired forward and back pipes) | `MaxFlow.h` | — | Max-flow |
| Spatial grid | `SpatialGrid.h` | — | Poisson disk, mouse picking |

What still comes from the standard library, because it is not a data structure:
`std::move` and `std::swap`, `std::sqrt`, fixed-size number types (`std::int64_t`),
`printf`, and in the tests and experiment the timer (`std::chrono`) and threads
(`std::thread`, `std::atomic`).

The one deliberate exception is `Tests/BasicStructuresTests.cpp`. It runs each of
our structures next to the standard-library version and checks that they always agree.
That only proves something if the answer we compare with is independent of our code.

The Unreal module still uses Unreal's own `TArray` for drawing data only: car
parts, mesh positions, lines of text and street plots. None of those take part in
the game's algorithms.

## 3. Algorithms used only to check our code (in `Tests/`)

| Algorithm | File | Checks |
|---|---|---|
| Bellman-Ford | `Tests/PoliceAlgorithmTests.cpp` | Dijkstra |
| Trying every set of junctions (2ⁿ subsets) and DFS | `Tests/PoliceAlgorithmTests.cpp` | Minimum cut |
| Trying every assignment (backtracking) | `Tests/PoliceAlgorithmTests.cpp` | Hungarian |
| Prim's algorithm on every pair of points | `Tests/CityTests.cpp` | Kruskal |
| Checking every pair of points | `Tests/CityTests.cpp` | Spatial grid, Poisson disk, Delaunay (empty circles, no crossings), convex hull |
| Plain minimax and plain Dijkstra | `Tests/SearchTests.cpp` | Alpha-beta gives the same answer, A* finds the same route |
