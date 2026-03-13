/*
 * ============================================================
 *  WORD SEARCH GAME  —  Improved C++ Implementation
 *  Features:
 *    - 8-direction word placement (all diagonals + reverse)
 *    - 3 difficulty levels (Easy / Medium / Hard)
 *    - Timer-based scoring with hints
 *    - Custom word input at runtime
 *    - Color-highlighted found words (ANSI terminal)
 *    - Persistent high-score tracking (file-based)
 * ============================================================
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <algorithm>
#include <ctime>
#include <cstdlib>
#include <sstream>
#include <map>
#include <set>
#include <chrono>
#include <iomanip>

// ── ANSI colour helpers ──────────────────────────────────────
namespace Color {
    const std::string RESET   = "\033[0m";
    const std::string BOLD    = "\033[1m";
    const std::string RED     = "\033[31m";
    const std::string GREEN   = "\033[32m";
    const std::string YELLOW  = "\033[33m";
    const std::string BLUE    = "\033[34m";
    const std::string MAGENTA = "\033[35m";
    const std::string CYAN    = "\033[36m";
    const std::string WHITE   = "\033[37m";

    // Cycle through distinct highlight colours per found word
    const std::vector<std::string> HIGHLIGHTS = {
        "\033[42m\033[30m",   // green bg
        "\033[41m\033[37m",   // red bg
        "\033[44m\033[37m",   // blue bg
        "\033[45m\033[37m",   // magenta bg
        "\033[43m\033[30m",   // yellow bg
        "\033[46m\033[30m",   // cyan bg
    };
}

// ── Difficulty settings ──────────────────────────────────────
struct Difficulty {
    std::string name;
    int  gridSize;     // N×N
    int  timeLimitSec; // 0 = unlimited
    int  numDirs;      // 4 = no reverse diag; 8 = all
    int  scoreMultiplier;
};

const Difficulty EASY   = { "Easy",   10, 0,   4, 1 };
const Difficulty MEDIUM = { "Medium", 13, 180, 6, 2 };
const Difficulty HARD   = { "Hard",   15, 120, 8, 3 };

// All 8 directions: { dRow, dCol }
const int DR[8] = {  0,  1,  1, -1,  0, -1, -1,  1 };
const int DC[8] = {  1,  0,  1,  1, -1,  0, -1, -1 };

// ── Utility ──────────────────────────────────────────────────
int randInt(int n) { return rand() % n; }

std::string toUpper(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = toupper(c);
    return r;
}

void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

// ── WordSearch class ─────────────────────────────────────────
class WordSearch {
public:
    // ── Construction ─────────────────────────────────────────
    WordSearch(const Difficulty& d, const std::vector<std::string>& words)
        : diff(d), size(d.gridSize),
          grid(d.gridSize, std::vector<char>(d.gridSize, ' ')),
          highlighted(d.gridSize, std::vector<int>(d.gridSize, -1))
    {
        srand(static_cast<unsigned>(time(nullptr)));
        for (const auto& w : words) placeWord(w);
        fillEmpty();
    }

    // ── Public API ───────────────────────────────────────────
    void display(bool showTimer = false, int secsLeft = 0) const {
        std::cout << Color::BOLD << "\n  ══ WORD SEARCH (" << diff.name << ") ══\n\n" << Color::RESET;

        // Column indices
        std::cout << "    ";
        for (int c = 0; c < size; c++)
            std::cout << std::setw(2) << c;
        std::cout << "\n\n";

        for (int r = 0; r < size; r++) {
            std::cout << std::setw(3) << r << " ";
            for (int c = 0; c < size; c++) {
                int hi = highlighted[r][c];
                if (hi >= 0) {
                    std::cout << Color::HIGHLIGHTS[hi % Color::HIGHLIGHTS.size()]
                              << " " << grid[r][c] << " " << Color::RESET;
                } else {
                    std::cout << Color::WHITE << " " << grid[r][c] << " " << Color::RESET;
                }
            }
            std::cout << "\n";
        }
        std::cout << "\n";

        // Word list
        std::cout << Color::BOLD << "  Words to find:\n" << Color::RESET;
        for (size_t i = 0; i < wordsToFind.size(); i++) {
            if (foundWords.count(wordsToFind[i])) {
                std::cout << Color::GREEN << "  [✓] " << wordsToFind[i] << Color::RESET;
            } else {
                std::cout << "  [ ] " << wordsToFind[i];
            }
            if ((i + 1) % 3 == 0) std::cout << "\n";
            else std::cout << "\t";
        }
        std::cout << "\n\n";

        std::cout << Color::YELLOW << "  Score: " << score << Color::RESET;
        if (showTimer && diff.timeLimitSec > 0) {
            std::cout << Color::CYAN << "   |   Time left: "
                      << secsLeft / 60 << ":" << std::setw(2) << std::setfill('0')
                      << secsLeft % 60 << std::setfill(' ') << Color::RESET;
        }
        std::cout << "\n\n";
    }

    // Returns true if guess was correct (updates state)
    bool guessWord(const std::string& input) {
        std::string word = toUpper(input);
        if (foundWords.count(word)) {
            std::cout << Color::YELLOW << "  Already found!\n" << Color::RESET;
            return false;
        }
        // Search grid for word (all 8 dirs)
        for (int r = 0; r < size; r++) {
            for (int c = 0; c < size; c++) {
                for (int dir = 0; dir < diff.numDirs; dir++) {
                    if (matchAt(word, r, c, dir)) {
                        markFound(word, r, c, dir);
                        int pts = static_cast<int>(word.size()) * 10 * diff.scoreMultiplier;
                        score += pts;
                        std::cout << Color::GREEN << "  ✓ Found \"" << word
                                  << "\"! +" << pts << " pts\n" << Color::RESET;
                        return true;
                    }
                }
            }
        }
        // Also try reverse (for directions < 8 that don't cover backwards)
        std::string rev(word.rbegin(), word.rend());
        for (int r = 0; r < size; r++) {
            for (int c = 0; c < size; c++) {
                for (int dir = 0; dir < diff.numDirs; dir++) {
                    if (matchAt(rev, r, c, dir)) {
                        markFound(word, r, c, dir, true);
                        int pts = static_cast<int>(word.size()) * 10 * diff.scoreMultiplier;
                        score += pts;
                        std::cout << Color::GREEN << "  ✓ Found \"" << word
                                  << "\" (reversed)! +" << pts << " pts\n" << Color::RESET;
                        return true;
                    }
                }
            }
        }
        std::cout << Color::RED << "  ✗ Not found. Try again.\n" << Color::RESET;
        return false;
    }

    // Give a hint: reveal first cell of a random unfound word
    void hint() {
        std::vector<std::string> remaining;
        for (const auto& w : wordsToFind)
            if (!foundWords.count(w)) remaining.push_back(w);
        if (remaining.empty()) { std::cout << "  All words found!\n"; return; }

        const std::string& w = remaining[randInt(static_cast<int>(remaining.size()))];
        score = std::max(0, score - 20);
        std::cout << Color::YELLOW << "  Hint (-20 pts): \"" << w
                  << "\" starts with '" << w[0] << "'\n" << Color::RESET;
    }

    bool allFound() const { return foundWords.size() == wordsToFind.size(); }
    int  getScore() const { return score; }
    int  foundCount() const { return static_cast<int>(foundWords.size()); }
    int  totalWords() const { return static_cast<int>(wordsToFind.size()); }
    void addTimeBonus(int secs) { score += secs * 5; }

private:
    Difficulty diff;
    int size;
    std::vector<std::vector<char>> grid;
    std::vector<std::vector<int>>  highlighted; // -1 = none, else colour index
    std::vector<std::string> wordsToFind;
    std::set<std::string>    foundWords;
    int score = 0;
    int colorCursor = 0;

    bool canPlace(const std::string& word, int r, int c, int dir) const {
        for (int i = 0; i < (int)word.size(); i++) {
            int nr = r + i * DR[dir];
            int nc = c + i * DC[dir];
            if (nr < 0 || nr >= size || nc < 0 || nc >= size) return false;
            if (grid[nr][nc] != ' ' && grid[nr][nc] != word[i]) return false;
        }
        return true;
    }

    void placeWord(const std::string& raw) {
        std::string word = toUpper(raw);
        int attempts = 0;
        while (attempts++ < 500) {
            int r   = randInt(size);
            int c   = randInt(size);
            int dir = randInt(diff.numDirs);
            if (canPlace(word, r, c, dir)) {
                for (int i = 0; i < (int)word.size(); i++)
                    grid[r + i*DR[dir]][c + i*DC[dir]] = word[i];
                wordsToFind.push_back(word);
                return;
            }
        }
        std::cerr << "  Warning: could not place \"" << word << "\"\n";
    }

    void fillEmpty() {
        for (int r = 0; r < size; r++)
            for (int c = 0; c < size; c++)
                if (grid[r][c] == ' ')
                    grid[r][c] = 'A' + randInt(26);
    }

    bool matchAt(const std::string& word, int r, int c, int dir) const {
        for (int i = 0; i < (int)word.size(); i++) {
            int nr = r + i * DR[dir];
            int nc = c + i * DC[dir];
            if (nr < 0 || nr >= size || nc < 0 || nc >= size) return false;
            if (grid[nr][nc] != word[i]) return false;
        }
        return true;
    }

    void markFound(const std::string& word, int r, int c, int dir, bool reversed = false) {
        std::string actual = reversed ? std::string(word.rbegin(), word.rend()) : word;
        int col = colorCursor++;
        for (int i = 0; i < (int)actual.size(); i++)
            highlighted[r + i*DR[dir]][c + i*DC[dir]] = col;
        foundWords.insert(word);
    }
};

// ── High-score file ──────────────────────────────────────────
struct HighScore { std::string name; int score; std::string diff; };

std::vector<HighScore> loadScores(const std::string& path) {
    std::vector<HighScore> v;
    std::ifstream f(path);
    if (!f) return v;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream ss(line);
        HighScore h;
        if (ss >> h.score >> h.diff) {
            std::getline(ss >> std::ws, h.name);
            v.push_back(h);
        }
    }
    std::sort(v.begin(), v.end(), [](const HighScore& a, const HighScore& b){
        return a.score > b.score;
    });
    return v;
}

void saveScore(const std::string& path, const HighScore& h) {
    std::ofstream f(path, std::ios::app);
    if (f) f << h.score << " " << h.diff << " " << h.name << "\n";
}

void showScores(const std::string& path) {
    auto scores = loadScores(path);
    std::cout << Color::BOLD << "\n  ── HIGH SCORES ──\n" << Color::RESET;
    if (scores.empty()) { std::cout << "  No scores yet.\n"; return; }
    for (int i = 0; i < (int)std::min((int)scores.size(), 10); i++)
        std::cout << "  " << std::setw(2) << (i+1) << ". "
                  << std::setw(6) << scores[i].score << "  ["
                  << scores[i].diff << "]  " << scores[i].name << "\n";
    std::cout << "\n";
}

// ── Word banks ───────────────────────────────────────────────
const std::vector<std::string> BANK_EASY   = {"CODE","LOOP","ARRAY","CLASS","BOOL","INT","VOID","CPP","TYPE","NODE"};
const std::vector<std::string> BANK_MEDIUM = {"ENGINE","SEARCH","VECTOR","POINTER","STRING","STRUCT","QUEUE","STACK","GRAPH","PARSE"};
const std::vector<std::string> BANK_HARD   = {"ALGORITHM","RECURSION","ITERATOR","TEMPLATE","VIRTUAL","COMPILE","RUNTIME","LAMBDA","POLYMORPHISM"};

std::vector<std::string> getWordBank(const Difficulty& d) {
    if (d.name == "Easy")   return BANK_EASY;
    if (d.name == "Medium") return BANK_MEDIUM;
    return BANK_HARD;
}

// ── Main game loop ───────────────────────────────────────────
int main() {
    const std::string SCORE_FILE = "wordsearch_scores.txt";
    srand(static_cast<unsigned>(time(nullptr)));

    std::cout << Color::BOLD << Color::CYAN
              << "\n╔══════════════════════════╗\n"
              << "║   C++ WORD SEARCH GAME   ║\n"
              << "╚══════════════════════════╝\n" << Color::RESET;

    while (true) {
        // ── Main menu ──────────────────────────────────────
        std::cout << "\n  1. Play\n  2. High Scores\n  3. Quit\n\n  > ";
        int choice; std::cin >> choice; std::cin.ignore();
        if (choice == 3) { std::cout << "  Goodbye!\n"; break; }
        if (choice == 2) { showScores(SCORE_FILE); continue; }
        if (choice != 1) continue;

        // ── Choose difficulty ──────────────────────────────
        std::cout << "\n  Difficulty:\n  1. Easy (10×10, unlimited time)\n"
                  << "  2. Medium (13×13, 3 min)\n  3. Hard (15×15, 2 min)\n\n  > ";
        int dc; std::cin >> dc; std::cin.ignore();
        const Difficulty& diff = (dc == 3) ? HARD : (dc == 2) ? MEDIUM : EASY;

        // ── Custom words? ──────────────────────────────────
        std::cout << "\n  Use custom words? (y/n): ";
        char useCustom; std::cin >> useCustom; std::cin.ignore();
        std::vector<std::string> words;
        if (tolower(useCustom) == 'y') {
            std::cout << "  Enter words separated by spaces: ";
            std::string line; std::getline(std::cin, line);
            std::istringstream ss(line);
            std::string w;
            while (ss >> w) {
                w = toUpper(w);
                if (w.size() >= 3 && w.size() <= 12) words.push_back(w);
            }
        }
        if (words.size() < 3) {
            words = getWordBank(diff);
            std::cout << "  Using default word bank.\n";
        }

        // ── Create puzzle ──────────────────────────────────
        clearScreen();
        WordSearch game(diff, words);
        auto startTime = std::chrono::steady_clock::now();

        // ── Game loop ──────────────────────────────────────
        bool timedOut = false;
        while (!game.allFound()) {
            auto now  = std::chrono::steady_clock::now();
            int  elapsed = static_cast<int>(std::chrono::duration_cast<std::chrono::seconds>(now - startTime).count());
            int  left    = diff.timeLimitSec > 0 ? diff.timeLimitSec - elapsed : 0;

            if (diff.timeLimitSec > 0 && left <= 0) { timedOut = true; break; }

            clearScreen();
            game.display(true, left);

            std::cout << "  Commands: <WORD>  |  hint  |  quit\n  > ";
            std::string input; std::getline(std::cin, input);
            if (input.empty()) continue;
            if (toUpper(input) == "QUIT") break;
            if (toUpper(input) == "HINT") { game.hint(); continue; }
            game.guessWord(input);

            // Small pause to show result
            std::cout << "  (press Enter)\n"; std::cin.ignore();
        }

        // ── End-of-game summary ────────────────────────────
        clearScreen();
        auto now = std::chrono::steady_clock::now();
        int elapsed = static_cast<int>(std::chrono::duration_cast<std::chrono::seconds>(now - startTime).count());

        if (timedOut) {
            std::cout << Color::RED << "\n  ✗ TIME'S UP!\n" << Color::RESET;
        } else if (game.allFound()) {
            int timeBonus = diff.timeLimitSec > 0 ? std::max(0, diff.timeLimitSec - elapsed) * 5 : 0;
            game.addTimeBonus(timeBonus);
            std::cout << Color::GREEN << "\n  ✓ ALL WORDS FOUND!\n";
            if (timeBonus > 0)
                std::cout << "  Time bonus: +" << timeBonus << " pts\n";
            std::cout << Color::RESET;
        }

        game.display(false);
        std::cout << "  Found: " << game.foundCount() << "/" << game.totalWords()
                  << "   Final score: " << Color::BOLD << game.getScore() << Color::RESET << "\n\n";

        // ── Save score ─────────────────────────────────────
        std::cout << "  Enter your name for the leaderboard: ";
        std::string name; std::getline(std::cin, name);
        if (name.empty()) name = "Anonymous";
        saveScore(SCORE_FILE, {name, game.getScore(), diff.name});
        showScores(SCORE_FILE);
    }

    return 0;
}
