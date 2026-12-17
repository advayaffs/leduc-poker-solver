// Runs every experiment in the README and writes results/*.csv.
// Build: g++ -O3 -march=native -std=c++17 experiments.cpp -o leduc
#include <cstdio>
#include <string>
#include "leduc.hpp"

// An opponent built from equilibrium with one clear habit.
Table habit(const Game& g, const Table& nash, const std::string& kind) {
    Table t = nash;
    for (size_t n = 0; n < t.size(); ++n) {
        const Node& d = g.nodes[n];
        if (d.kind != Node::Decision) continue;
        for (auto& r : t[n]) {
            if (kind == "calls too much" && d.facing) { double x = 0.7 * r[0]; r[0] -= x; r[1] += x; }
            if (kind == "folds too much" && d.facing) { double x = 0.3 * r[1]; r[1] -= x; r[0] += x; }
            if (kind == "bluffs too much" && !d.facing) { double x = 0.3 * r[0]; r[0] -= x; r[1] += x; }
        }
    }
    return t;
}

// Best strategy for each seat when the opponent follows `model` with chance `trust`.
Table respond(const Game& g, const Table& model, double trust, int iters) {
    Table out = uniform(g);
    for (int seat = 0; seat < 2; ++seat) {
        Table mine;
        if (trust >= 1) { mine = uniform(g); best_value(g, seat, model, &mine); }
        else { Solver s(g, Method::CFRPlus); s.hero = seat; s.trust = trust; s.model = &model; s.iterate(iters); mine = s.average(); }
        for (size_t n = 0; n < out.size(); ++n) if (g.nodes[n].player == seat) out[n] = mine[n];
    }
    return out;
}

double winnings(const Game& g, const Table& mine, const Table& theirs) { return (value(g, 0, mine, theirs) + value(g, 1, mine, theirs)) / 2; }

// Estimate the opponent's habits from hands in which all cards are later shown.
// Every estimate starts from equilibrium, counted as `prior` imaginary hands.
Table observe(const Game& g, const Table& nash, const Table& opp, int hands, double prior, std::mt19937_64& rng) {
    Table count = nash;
    for (auto& n : count) for (auto& r : n) for (auto& x : r) x *= prior;
    std::array<int, 6> deck{0, 0, 1, 1, 2, 2};
    std::uniform_real_distribution<> U;
    for (int h = 0; h < hands; ++h) {
        std::shuffle(deck.begin(), deck.end(), rng);
        int me = h % 2, id = 0;
        while (g.nodes[id].kind == Node::Decision || g.nodes[id].kind == Node::Chance) {
            const Node& n = g.nodes[id];
            if (n.kind == Node::Chance) { id = n.next[deck[2]]; continue; }
            int i = deck[n.player]; const auto& p = n.player == me ? nash[id][i] : opp[id][i];
            double u = U(rng); size_t a = 0;
            while (a + 1 < n.next.size() && u >= p[a]) u -= p[a++];
            if (n.player != me) count[id][i][a] += 1;
            id = n.next[a];
        }
    }
    for (auto& n : count) for (auto& r : n) { double z = r[0] + r[1] + r[2]; if (z > 0) for (auto& x : r) x /= z; }
    return count;
}

int main() {
    Game g;
    FILE* f = fopen("results/convergence.csv", "w");
    fprintf(f, "method,iterations,visits,exploitability\n");
    const std::pair<const char*, Method> methods[] = {{"CFR", Method::CFR}, {"CFR+", Method::CFRPlus}, {"DCFR", Method::DCFR}};
    for (auto& [name, m] : methods) {
        Solver s(g, m);
        for (int next = 1; next <= 16384; next *= 2) {
            s.iterate(next - s.t);
            fprintf(f, "%s,%d,%ld,%.10f\n", name, s.t, s.visits, exploitability(g, s.average()));
        }
    }
    for (unsigned seed = 0; seed < 10; ++seed) {
        Sampler s(g, seed); long done = 0;
        for (long next = 64; next <= 1L << 22; next *= 4) {
            s.iterate(int(next - done)); done = next;
            fprintf(f, "Sampled CFR %u,%ld,%ld,%.10f\n", seed, done, s.visits, exploitability(g, s.s.average()));
        }
    }
    fclose(f);

    Solver s(g, Method::CFRPlus); s.iterate(20000);
    Table nash = s.average();
    printf("nodes %zu | first-seat value %.6f | exploitability %.2e\n", g.nodes.size(), value(g, 0, nash, nash), exploitability(g, nash));

    f = fopen("results/frontier.csv", "w");
    fprintf(f, "opponent,trust,winnings,exploitability\n");
    const char* kinds[] = {"calls too much", "folds too much", "bluffs too much"};
    for (auto k : kinds) {
        Table opp = habit(g, nash, k);
        for (double p : {0., .1, .2, .3, .4, .5, .6, .7, .8, .9, .95, 1.}) {
            Table r = respond(g, opp, p, 3000);
            fprintf(f, "%s,%.2f,%.6f,%.6f\n", k, p, winnings(g, r, opp), exploitability(g, r));
        }
    }
    fclose(f);

    f = fopen("results/learning.csv", "w");
    fprintf(f, "opponent,hands,trust,repeat,winnings,exploitability\n");
    std::mt19937_64 rng(7);
    for (auto k : kinds) {
        Table opp = habit(g, nash, k);
        for (int hands : {0, 30, 100, 300, 1000, 3000, 10000, 100000})
            for (int rep = 0; rep < (hands ? 200 : 1); ++rep) {
                Table model = observe(g, nash, opp, hands, 5, rng);
                for (double p : {.25, .5, .75, 1.}) {
                    Table r = respond(g, model, p, 400);
                    fprintf(f, "%s,%d,%.2f,%d,%.6f,%.6f\n", k, hands, p, rep, winnings(g, r, opp), exploitability(g, r));
                }
            }
    }
    fclose(f);
}
