// Text interface to the engine, in the style of UCI (the protocol chess programs use).
//
//   setoption name Rule value one|nolimit      own pieces one move may remove
//   setoption name Limit value 0..99           own pieces each side may remove per game, 99 = no limit
//   position startpos [moves e2e4 e7e8q ...]
//   go [depth N] [movetime MS] [multipv N] [margin CENTIPAWNS]
//   stop | isready | quit
//
// From the command line: ./trample perft "<position>" <depth>, or ./trample check < positions
#include "engine.hpp"
#include <map>
#include <sstream>
#include <thread>

static Pos board;
static bool ready = true;  // false after a position that could not be set up
static thread worker;

static void finish() {
    halt = true;
    if (worker.joinable()) worker.join();
    halt = false;
}

static string scoreText(int v) {
    if (abs(v) < MATE - 200) return "cp " + to_string(v);
    int moves = (MATE - abs(v) + 1) / 2;
    return "mate " + to_string(v > 0 ? moves : -moves);
}

static bool setPosition(istringstream& in, int limit) {
    string word;
    in >> word;
    if (word != "startpos") return false;
    board = start(limit, limit);
    rn = 0;
    in >> word;
    while (in >> word) {
        Mv m[512];
        int n = legal(board, m), i = 0;
        while (i < n && uci(m[i]) != word) i++;
        if (i == n || rn > 8000) {
            printf("error illegal move %s\n", word.c_str());
            return false;
        }
        rep[rn++] = board.h;
        make(board, m[i]);
    }
    return true;
}

static void go(istringstream& in) {
    map<string, int> o{{"depth", 60}, {"movetime", 0}, {"multipv", 1}, {"margin", 0}};
    string k;
    int v;
    while (in >> k >> v) o[k] = v;
    Mv m[512];
    if (!ready || !legal(board, m)) {
        puts("bestmove none");
        return;
    }
    auto began = chrono::steady_clock::now();
    cap = ~0ull;
    deadline = o["movetime"] > 0 ? began + chrono::milliseconds(o["movetime"])
                                 : chrono::steady_clock::time_point::max();
    for (auto& a : hist)
        for (int& x : a) x /= 8;
    memset(kil, 0, sizeof kil);
    worker = thread([o, began]() mutable {
        static mt19937 g(random_device{}());
        Line best = analyse(
            board, max(1, min(o["depth"], 60)), o["multipv"], o["margin"], g,
            [&](int d, int i, const Line& l) {
                long long ms =
                    chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - began).count();
                string pv;
                for (const Mv& x : l.pv) pv += " " + uci(x);
                printf("info depth %d multipv %d score %s nodes %llu time %lld pv%s\n", d, i,
                       scoreText(l.score).c_str(), (unsigned long long)nodes, ms, pv.c_str());
            });
        printf("bestmove %s\n", uci(best.m).c_str());
    });
}

// Compares the rules with positions written by tests/positions.js.
static uint32_t fnv(const string& s, uint32_t h) {
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}
static int checkRules() {
    string line;
    U n = 0, moves = 0, bad = 0;
    auto to64 = [](int s) { return (s / 10 - 2) * 8 + s % 10 - 1; };
    while (getline(cin, line)) {
        istringstream in(line);
        Pos p = parse(in);
        int count, inCheck;
        uint32_t h1, h2, g1 = 0, g2 = 0;
        in >> p.half >> count >> inCheck >> h1 >> h2;
        Mv m[512];
        int k = legal(p, m);
        for (int i = 0; i < k; i++) {
            Pos c = p;
            make(c, m[i]);
            string gone;
            eachTrampled(p, m[i], [&](int q) { gone += (gone.empty() ? "" : "+") + to_string(to64(q)); });
            string s = to_string(to64(m[i].f)) + "," + to_string(to64(m[i].t)) + "," +
                       (gone.empty() ? "-1" : gone) + "," + (m[i].pr ? string(1, ".pnbrq"[m[i].pr]) : "-") +
                       ":" + text(c) + " " + to_string(c.half);
            g1 += fnv(s, 2166136261u);
            g2 += fnv(s, 84696351u);
            if (c.h != hashOf(c)) {
                bad++;
                printf("HASH %s\n", line.c_str());
            }
        }
        if (k != count || check(p, p.w) != (inCheck != 0) || g1 != h1 || g2 != h2)
            if (bad++ < 5) printf("MISMATCH game=%d engine=%d | %s\n", count, k, line.c_str());
        n++;
        moves += k;
    }
    printf("engine:    %llu positions, %llu moves, %llu mismatches\n", (unsigned long long)n,
           (unsigned long long)moves, (unsigned long long)bad);
    return bad || !n;
}

int main(int c, char** a) {
    init();
    setvbuf(stdout, nullptr, _IOLBF, 0);
    if (c == 4 && !strcmp(a[1], "perft")) {
        istringstream in(a[2]);
        Pos p = parse(in);
        printf("%llu\n", (unsigned long long)perft(p, atoi(a[3])));
        return 0;
    }
    if (c == 2 && !strcmp(a[1], "check")) return checkRules();
    int limit = 99;
    board = start(limit, limit);
    string line;
    while (getline(cin, line)) {
        istringstream in(line);
        string cmd;
        in >> cmd;
        if (cmd == "quit") break;
        if (cmd == "isready") {
            puts("readyok");
            continue;
        }
        finish();
        if (cmd == "position")
            ready = setPosition(in, limit);
        else if (cmd == "go")
            go(in);
        else if (cmd == "setoption") {
            string word, name, value;
            in >> word >> name >> word >> value;
            if (name == "Rule") {
                bool many = value == "nolimit";
                if (many != MANY) clearAll();
                MANY = many;
            } else if (name == "Limit")
                limit = max(0, min(99, atoi(value.c_str())));
        } else if (cmd == "uci")
            puts(
                "id name Trample chess\noption name Rule type combo default one var one var nolimit\noption "
                "name Limit type spin default 99 min 0 max 99\nuciok");
    }
    finish();
    return 0;
}
