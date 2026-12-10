# Table Tennis Freestyle

A small C++17 terminal game: move your racket with the arrow keys, keep the ball bouncing, and use **Space** to attempt a freestyle trick. A normal racket bounce earns 1 point; a bounce during the trick window earns 6 total points (the bounce point plus a 5-point trick bonus). Your best score is saved in `table_tennis_highscore.txt` in the directory where you launch the game.

## Build and run

### Linux / macOS

```sh
g++ -std=c++17 -O2 -Wall -Wextra -pedantic src/main.cpp -o table-tennis
./table-tennis
```

### Windows (MinGW-w64)

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic src/main.cpp -o table-tennis.exe
.\table-tennis.exe
```

The game runs in a terminal that supports ANSI escape sequences. Use the **arrow keys** to move the racket, **Space** to activate a trick attempt (land a bounce within about one second for the bonus), and **Q** to quit. After a round, press **R** to play again or **Q** to exit.
