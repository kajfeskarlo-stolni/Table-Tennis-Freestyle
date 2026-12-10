#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace {
constexpr int WIDTH = 64;
constexpr int HEIGHT = 22;
constexpr int PADDLE_WIDTH = 5;
constexpr int PADDLE_Y = HEIGHT - 4;
constexpr double GRAVITY = 18.0;
constexpr double FRAME_SECONDS = 1.0 / 30.0;

class Terminal {
public:
    Terminal() {
#ifdef _WIN32
        HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (GetConsoleMode(output, &mode)) {
            oldOutputMode_ = mode;
            SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
#else
        if (isatty(STDIN_FILENO)) {
            tcgetattr(STDIN_FILENO, &oldTermios_);
            termios raw = oldTermios_;
            raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
            raw.c_cc[VMIN] = 0;
            raw.c_cc[VTIME] = 0;
            tcsetattr(STDIN_FILENO, TCSANOW, &raw);
            oldFlags_ = fcntl(STDIN_FILENO, F_GETFL, 0);
            fcntl(STDIN_FILENO, F_SETFL, oldFlags_ | O_NONBLOCK);
            configured_ = true;
        }
#endif
        std::cout << "\033[?25l\033[2J" << std::flush;
    }

    ~Terminal() {
        std::cout << "\033[?25h\033[0m\n" << std::flush;
#ifdef _WIN32
        if (oldOutputMode_) SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), oldOutputMode_);
#else
        if (configured_) {
            tcsetattr(STDIN_FILENO, TCSANOW, &oldTermios_);
            fcntl(STDIN_FILENO, F_SETFL, oldFlags_);
        }
#endif
    }

    char readKey() {
#ifdef _WIN32
        if (!_kbhit()) return 0;
        int key = _getch();
        if (key == 0 || key == 224) {
            int arrow = _getch();
            if (arrow == 72) return 'U';
            if (arrow == 80) return 'D';
            if (arrow == 75) return 'L';
            if (arrow == 77) return 'R';
            return 0;
        }
        return static_cast<char>(key);
#else
        char c = 0;
        if (read(STDIN_FILENO, &c, 1) != 1) return 0;
        if (c != '\033') return c;
        char sequence[2]{};
        if (read(STDIN_FILENO, &sequence[0], 1) != 1 ||
            read(STDIN_FILENO, &sequence[1], 1) != 1 || sequence[0] != '[') return 0;
        switch (sequence[1]) {
            case 'A': return 'U';
            case 'B': return 'D';
            case 'C': return 'R';
            case 'D': return 'L';
            default: return 0;
        }
#endif
    }

private:
#ifdef _WIN32
    DWORD oldOutputMode_ = 0;
#else
    termios oldTermios_{};
    int oldFlags_ = 0;
    bool configured_ = false;
#endif
};

struct Game {
    double ballX = WIDTH / 2.0;
    double ballY = 5.0;
    double velocityX = 7.0;
    double velocityY = 0.0;
    int paddleX = WIDTH / 2;
    int paddleY = PADDLE_Y;
    int score = 0;
    int best = 0;
    int trickWindow = 0;
    bool gameOver = false;
    std::string message = "Keep the ball in the air!";
};

int loadBestScore() {
    std::ifstream file("table_tennis_highscore.txt");
    int best = 0;
    if (file >> best) return std::max(0, best);
    return 0;
}

void saveBestScore(int score) {
    std::ofstream file("table_tennis_highscore.txt");
    if (file) file << score << '\n';
}

void draw(const Game& game) {
    char screen[HEIGHT][WIDTH];
    for (auto& row : screen) std::fill(std::begin(row), std::end(row), ' ');
    for (int x = 0; x < WIDTH; ++x) screen[0][x] = screen[HEIGHT - 1][x] = '=';
    for (int y = 1; y < HEIGHT - 1; ++y) screen[y][0] = screen[y][WIDTH - 1] = '|';
    for (int i = -PADDLE_WIDTH / 2; i <= PADDLE_WIDTH / 2; ++i) {
        const int x = game.paddleX + i;
        if (x > 0 && x < WIDTH - 1 && game.paddleY > 0 && game.paddleY < HEIGHT - 1)
            screen[game.paddleY][x] = '#';
    }
    const int bx = static_cast<int>(std::round(game.ballX));
    const int by = static_cast<int>(std::round(game.ballY));
    if (bx > 0 && bx < WIDTH - 1 && by > 0 && by < HEIGHT - 1) screen[by][bx] = 'o';

    std::cout << "\033[H";
    for (const auto& row : screen) std::cout.write(row, WIDTH) << '\n';
    std::cout << "  TABLE TENNIS FREESTYLE    Score: " << game.score
              << "    Best: " << game.best << "\n"
              << "  Arrows: move racket   Space: trick (+5 on next bounce)   Q: quit\n"
              << "  " << game.message << "\033[K\n" << std::flush;
}

void startRound(Game& game) {
    game = Game{};
    game.best = loadBestScore();
    game.ballX = WIDTH / 2.0;
    game.ballY = 5.0;
    game.velocityX = (std::rand() % 2 == 0 ? -1.0 : 1.0) * (5.0 + std::rand() % 5);
    game.paddleX = WIDTH / 2;
    game.paddleY = PADDLE_Y;
}

void runGame(Terminal& terminal) {
    Game game;
    startRound(game);
    auto previous = std::chrono::steady_clock::now();
    while (!game.gameOver) {
        const auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - previous).count();
        previous = now;
        dt = std::min(dt, 0.05);

        char key;
        while ((key = terminal.readKey()) != 0) {
            switch (key) {
                case 'L': game.paddleX -= 2; break;
                case 'R': game.paddleX += 2; break;
                case 'U': game.paddleY = std::max(3, game.paddleY - 1); break;
                case 'D': game.paddleY = std::min(HEIGHT - 3, game.paddleY + 1); break;
                case ' ': game.trickWindow = 30; game.message = "Trick ready! Land a bounce soon for +5."; break;
                case 'q': case 'Q': game.gameOver = true; break;
            }
        }
        if (game.gameOver) break;

        game.paddleX = std::clamp(game.paddleX, 3, WIDTH - 4);
        if (game.trickWindow > 0) --game.trickWindow;
        game.velocityY += GRAVITY * dt;
        game.ballX += game.velocityX * dt;
        game.ballY += game.velocityY * dt;
        if (game.ballX <= 1.5 || game.ballX >= WIDTH - 2.5) {
            game.ballX = std::clamp(game.ballX, 1.5, WIDTH - 2.5);
            game.velocityX *= -1.0;
        }

        if (game.velocityY > 0 && game.ballY >= game.paddleY - 0.6 &&
            game.ballY <= game.paddleY + 1.2 &&
            std::abs(game.ballX - game.paddleX) <= PADDLE_WIDTH / 2.0 + 0.8) {
            game.ballY = game.paddleY - 0.7;
            game.velocityY = -std::max(9.0, std::abs(game.velocityY) * 0.92);
            game.velocityX += (game.ballX - game.paddleX) * 1.5;
            game.velocityX = std::clamp(game.velocityX, -16.0, 16.0);
            ++game.score;
            if (game.trickWindow > 0) {
                game.score += 5;
                game.trickWindow = 0;
                game.message = "Freestyle trick! +5 bonus points!";
            } else {
                game.message = "Bounce! +1 point.";
            }
        }

        if (game.ballY >= HEIGHT - 2) game.gameOver = true;
        game.best = std::max(game.best, game.score);
        draw(game);
        std::this_thread::sleep_for(std::chrono::milliseconds(33));
    }

    if (game.score > loadBestScore()) saveBestScore(game.score);
    std::cout << "\033[H\033[2J"
              << "TABLE TENNIS FREESTYLE\n\n"
              << (game.score == 0 && game.gameOver ? "Game over or quit!\n" : "Game over!\n")
              << "Your score: " << game.score << "\n"
              << "High score: " << std::max(game.best, loadBestScore()) << "\n\n"
              << "Press R to play again or Q to quit.\n" << std::flush;
}
} // namespace

int main() {
    std::srand(static_cast<unsigned int>(std::chrono::steady_clock::now().time_since_epoch().count()));
    Terminal terminal;
    while (true) {
        runGame(terminal);
        char key = 0;
        while (key != 'r' && key != 'R' && key != 'q' && key != 'Q') {
            key = terminal.readKey();
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
        if (key == 'q' || key == 'Q') break;
    }
    return 0;
}
