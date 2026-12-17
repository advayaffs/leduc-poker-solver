// Build: g++ -O2 -std=c++17 tests.cpp -o tests && ./tests
#include <cstdio>
#include <cstdlib>
#include "leduc.hpp"
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

// Slow, separate evaluation: enumerate every ordered deal of real cards.
double play_out(const Game& g, int id, const Table* p, const int* card, int k) {
    const Node& n = g.nodes[id];
    if (n.kind == Node::Fold) return n.player == 0 ? -n.paid[0] : n.paid[1];
    if (n.kind == Node::Showdown) return Game::compare(card[0], card[1], k) * n.paid[0];
    if (n.kind == Node::Chance) return play_out(g, n.next[k], p, card, k);
    double v = 0;
    for (size_t a = 0; a < n.next.size(); ++a) v += p[n.player][id][card[n.player]][a] * play_out(g, n.next[a], p, card, k);
    return v;
}
double by_cards(const Game& g, const Table& a, const Table& b) {
    const int deck[6] = {0, 0, 1, 1, 2, 2}; const Table p[2] = {a, b}; double s = 0;
    for (int x = 0; x < 6; ++x) for (int y = 0; y < 6; ++y) for (int z = 0; z < 6; ++z)
        if (x != y && y != z && x != z) { int c[2] = {deck[x], deck[y]}; s += play_out(g, 0, p, c, deck[z]); }
    return s / 120;
}

int main() {
    Game g; int sets = 0;
    for (auto& n : g.nodes) if (n.kind == Node::Decision) sets += 3;
    CHECK(sets == 288);                                    // the standard count for Leduc

    double w = 0, wk = 0;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { w += Game::weight(i, j, -1); for (int k = 0; k < 3; ++k) wk += Game::weight(i, j, k); }
    CHECK(std::abs(w - 1) < 1e-12 && std::abs(wk - 1) < 1e-12);

    Table u = uniform(g); Solver s(g, Method::CFRPlus); s.iterate(5000); Table nash = s.average();
    CHECK(std::abs(value(g, 0, u, nash) - by_cards(g, u, nash)) < 1e-12);   // fast walk = card by card
    CHECK(std::abs(value(g, 0, u, nash) + value(g, 1, nash, u)) < 1e-12);   // zero-sum
    CHECK(std::abs(value(g, 0, nash, nash) + 0.0856) < 1e-4);               // published game value
    CHECK(exploitability(g, nash) < 1e-4 && exploitability(g, u) > 2);

    Table best = uniform(g); double claimed = best_value(g, 0, u, &best);
    CHECK(std::abs(value(g, 0, best, u) - claimed) < 1e-12);                // best response earns what it claims
    std::mt19937_64 rng(1); std::uniform_real_distribution<> U;
    for (int r = 0; r < 200; ++r) {
        Table t = u;
        for (size_t n = 0; n < t.size(); ++n) for (auto& row : t[n]) { double z = 0; for (size_t a = 0; a < g.nodes[n].next.size(); ++a) z += row[a] = U(rng); if (z > 0) for (auto& x : row) x /= z; }
        CHECK(value(g, 0, t, u) <= claimed + 1e-12);
    }
    for (Method m : {Method::CFR, Method::DCFR}) { Solver x(g, m); x.iterate(3000); CHECK(exploitability(g, x.average()) < 1e-2); }
    Sampler mc(g, 3); mc.iterate(400000); CHECK(exploitability(g, mc.s.average()) < 0.05);

    // With no trust in the model, the response is an equilibrium; with trust it earns more.
    Solver a(g, Method::CFRPlus); a.hero = 0; a.trust = 0; a.model = &u; a.iterate(3000);
    Solver b(g, Method::CFRPlus); b.hero = 0; b.trust = .5; b.model = &u; b.iterate(3000);
    CHECK(best_value(g, 1, a.average()) < 0.0856 + 1e-3);
    CHECK(value(g, 0, b.average(), u) > value(g, 0, a.average(), u));
    puts("all tests passed");
}
