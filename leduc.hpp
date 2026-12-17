// Leduc poker: game tree, solvers and exact evaluation.
//
// Deck: two each of J, Q, K. Each player antes 1 and gets one card. After a
// betting round (bet size 2) one public card is shown, then a second round
// (bet size 4). At most two bets or raises per round. A pair with the public
// card wins; otherwise the higher card wins.
//
// Values are kept per private rank (a vector of three), so one walk of the
// public tree handles every deal at once.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>

using Vec = std::array<double, 3>;

struct Node {
    enum Kind { Decision, Chance, Fold, Showdown } kind;
    int player = -1;                // who acts (Decision) or who folded (Fold)
    int pub = -1;                   // public rank, -1 before it is shown
    std::array<int, 2> paid{1, 1};  // chips each player has put in
    std::vector<int> next;          // children; order is fold/check, call/bet, raise
    bool facing = false;            // is there a bet to call?
};

class Game {
public:
    std::vector<Node> nodes;
    Game() { build(0, -1, {1, 1}, 0, false, false); }

    // Chance weight that the players hold ranks i and j (and the public card is k).
    static double weight(int i, int j, int k) {
        double w = 2.0 * (2 - (i == j)) / 30.0;
        return k < 0 ? w : w * (2 - (i == k) - (j == k)) / 4.0;
    }
    // +1 if rank i beats j, -1 if it loses, 0 for a tie.
    static int compare(int i, int j, int k) {
        int a = i + 10 * (i == k), b = j + 10 * (j == k);
        return (a > b) - (a < b);
    }

private:
    int add(Node n) { nodes.push_back(std::move(n)); return int(nodes.size()) - 1; }

    int end_round(int pub, std::array<int, 2> paid) {
        if (pub >= 0) { Node n; n.kind = Node::Showdown; n.pub = pub; n.paid = paid; return add(n); }
        Node n; n.kind = Node::Chance; n.paid = paid;
        int id = add(n);
        for (int k = 0; k < 3; ++k) { int c = build(0, k, paid, 0, false, false); nodes[id].next.push_back(c); }
        return id;
    }

    int build(int player, int pub, std::array<int, 2> paid, int raises, bool facing, bool checked) {
        const int size = pub < 0 ? 2 : 4;
        Node n; n.kind = Node::Decision; n.player = player; n.pub = pub; n.paid = paid; n.facing = facing;
        int id = add(n), c;
        if (facing) {
            Node f; f.kind = Node::Fold; f.player = player; f.pub = pub; f.paid = paid;
            c = add(f); nodes[id].next.push_back(c);
            auto called = paid; called[player] = paid[1 - player];
            c = end_round(pub, called); nodes[id].next.push_back(c);
            if (raises < 2) {
                auto up = called; up[player] += size;
                c = build(1 - player, pub, up, raises + 1, true, false); nodes[id].next.push_back(c);
            }
        } else {
            c = checked ? end_round(pub, paid) : build(1 - player, pub, paid, raises, false, true);
            nodes[id].next.push_back(c);
            auto bet = paid; bet[player] += size;
            c = build(1 - player, pub, bet, raises + 1, true, false); nodes[id].next.push_back(c);
        }
        return id;
    }
};

// policy[node][rank][action]
using Table = std::vector<std::array<std::array<double, 3>, 3>>;

inline Table uniform(const Game& g) {
    Table t(g.nodes.size());
    for (size_t n = 0; n < t.size(); ++n)
        for (auto& row : t[n])
            for (size_t a = 0; a < 3; ++a) row[a] = a < g.nodes[n].next.size() ? 1.0 / g.nodes[n].next.size() : 0;
    return t;
}

// Payoff to `hero` for each of hero's ranks, given the opponent's reach by rank.
inline Vec terminal(const Node& n, int hero, const Vec& opp) {
    Vec v{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            double pay;
            if (n.kind == Node::Fold) pay = n.player == hero ? -n.paid[hero] : n.paid[1 - hero];
            else pay = Game::compare(i, j, n.pub) * n.paid[hero];
            v[i] += Game::weight(i, j, n.pub) * opp[j] * pay;
        }
    return v;
}

// Hero's value per rank when hero plays `mine` (or a best response if mine is null).
inline Vec walk(const Game& g, int id, int hero, const Table* mine, const Table& theirs, Vec opp, Table* out = nullptr) {
    const Node& n = g.nodes[id];
    Vec v{};
    if (n.kind == Node::Fold || n.kind == Node::Showdown) return terminal(n, hero, opp);
    if (n.kind == Node::Chance) {
        for (int c : n.next) { Vec x = walk(g, c, hero, mine, theirs, opp, out); for (int i = 0; i < 3; ++i) v[i] += x[i]; }
        return v;
    }
    if (n.player != hero) {
        for (size_t a = 0; a < n.next.size(); ++a) {
            Vec o = opp; for (int j = 0; j < 3; ++j) o[j] *= theirs[id][j][a];
            Vec x = walk(g, n.next[a], hero, mine, theirs, o, out);
            for (int i = 0; i < 3; ++i) v[i] += x[i];
        }
        return v;
    }
    std::array<Vec, 3> x{};
    for (size_t a = 0; a < n.next.size(); ++a) x[a] = walk(g, n.next[a], hero, mine, theirs, opp, out);
    for (int i = 0; i < 3; ++i) {
        if (mine) { for (size_t a = 0; a < n.next.size(); ++a) v[i] += (*mine)[id][i][a] * x[a][i]; continue; }
        size_t best = 0;
        for (size_t a = 1; a < n.next.size(); ++a) if (x[a][i] > x[best][i] + 1e-15) best = a;
        v[i] = x[best][i];
        if (out) { (*out)[id][i] = {0, 0, 0}; (*out)[id][i][best] = 1; }
    }
    return v;
}

inline double sum(const Vec& v) { return v[0] + v[1] + v[2]; }
inline double value(const Game& g, int hero, const Table& mine, const Table& theirs) { return sum(walk(g, 0, hero, &mine, theirs, {1, 1, 1})); }
inline double best_value(const Game& g, int hero, const Table& theirs, Table* out = nullptr) { return sum(walk(g, 0, hero, nullptr, theirs, {1, 1, 1}, out)); }

// Average amount a perfect opponent wins per hand, over both seats.
inline double exploitability(const Game& g, const Table& p) { return (best_value(g, 0, p) + best_value(g, 1, p)) / 2; }

enum class Method { CFR, CFRPlus, DCFR };

class Solver {
public:
    const Game& g;
    Method method;
    Table regret, total;
    long visits = 0;
    int t = 0;
    // Restricted Nash response: with chance `trust` the opponent plays `model`.
    int hero = -1;
    double trust = 0;
    const Table* model = nullptr;

    Solver(const Game& game, Method m) : g(game), method(m), regret(game.nodes.size()), total(game.nodes.size()) {
        for (auto& n : regret) for (auto& r : n) r.fill(0);
        for (auto& n : total) for (auto& r : n) r.fill(0);
    }

    std::array<double, 3> current(int id, int i) const {
        std::array<double, 3> s{}; size_t k = g.nodes[id].next.size(); double z = 0;
        for (size_t a = 0; a < k; ++a) z += s[a] = std::max(0.0, regret[id][i][a]);
        for (size_t a = 0; a < k; ++a) s[a] = z > 0 ? s[a] / z : 1.0 / k;
        return s;
    }

    void iterate(int count) {
        for (int c = 0; c < count; ++c) {
            ++t;
            for (int p = 0; p < 2; ++p) {
                pass(0, p, {1, 1, 1}, {1, 1, 1}, {1, 1, 1});
                if (method == Method::DCFR) discount(p);
            }
        }
    }

    Table average() const {
        Table out = uniform(g);
        for (size_t n = 0; n < out.size(); ++n)
            for (int i = 0; i < 3; ++i) {
                double z = total[n][i][0] + total[n][i][1] + total[n][i][2];
                if (z > 0) for (int a = 0; a < 3; ++a) out[n][i][a] = total[n][i][a] / z;
            }
        return out;
    }

private:
    // DCFR (Brown and Sandholm, 2019) with alpha 1.5, beta 0, gamma 2.
    void discount(int p) {
        double pos = std::pow(t, 1.5); pos /= pos + 1;
        double avg = std::pow(double(t) / (t + 1), 2);
        for (size_t n = 0; n < regret.size(); ++n) {
            if (g.nodes[n].kind != Node::Decision || g.nodes[n].player != p) continue;
            for (int i = 0; i < 3; ++i) for (int a = 0; a < 3; ++a) {
                regret[n][i][a] *= regret[n][i][a] > 0 ? pos : 0.5;
                total[n][i][a] *= avg;
            }
        }
    }

    // `free` is the opponent's reach when adapting, `fixed` when playing the model.
    Vec pass(int id, int me, Vec mine, Vec free, Vec fixed) {
        const Node& n = g.nodes[id];
        if (n.kind == Node::Fold || n.kind == Node::Showdown) {
            Vec opp = free;
            if (me == hero) for (int j = 0; j < 3; ++j) opp[j] = (1 - trust) * free[j] + trust * fixed[j];
            return terminal(n, me, opp);
        }
        Vec v{};
        if (n.kind == Node::Chance) {
            for (int c : n.next) { Vec x = pass(c, me, mine, free, fixed); for (int i = 0; i < 3; ++i) v[i] += x[i]; }
            return v;
        }
        visits += 3;
        size_t k = n.next.size();
        std::array<std::array<double, 3>, 3> s;
        for (int i = 0; i < 3; ++i) s[i] = current(id, i);
        if (n.player != me) {
            for (size_t a = 0; a < k; ++a) {
                Vec f = free, x = fixed;
                for (int j = 0; j < 3; ++j) { f[j] *= s[j][a]; if (model) x[j] *= (*model)[id][j][a]; }
                Vec y = pass(n.next[a], me, mine, f, x);
                for (int i = 0; i < 3; ++i) v[i] += y[i];
            }
            return v;
        }
        std::array<Vec, 3> x{};
        for (size_t a = 0; a < k; ++a) {
            Vec m = mine; for (int i = 0; i < 3; ++i) m[i] *= s[i][a];
            x[a] = pass(n.next[a], me, m, free, fixed);
            for (int i = 0; i < 3; ++i) v[i] += s[i][a] * x[a][i];
        }
        double w = method == Method::CFRPlus ? t : 1;
        for (int i = 0; i < 3; ++i) for (size_t a = 0; a < k; ++a) {
            double& r = regret[id][i][a];
            r += x[a][i] - v[i];
            if (method == Method::CFRPlus) r = std::max(r, 0.0);
            total[id][i][a] += w * mine[i] * s[i][a];
        }
        return v;
    }
};

// Monte Carlo CFR with external sampling: one random deal per pass.
class Sampler {
public:
    Solver s;
    std::mt19937_64 rng;
    long visits = 0;
    Sampler(const Game& g, unsigned seed) : s(g, Method::CFR), rng(seed) {}
    void iterate(int count) {
        std::array<int, 6> deck{0, 0, 1, 1, 2, 2};
        for (int c = 0; c < count; ++c) for (int p = 0; p < 2; ++p) {
            std::shuffle(deck.begin(), deck.end(), rng);
            pass(0, p, {deck[0], deck[1]}, deck[2]);
        }
    }
private:
    double pass(int id, int me, std::array<int, 2> card, int pub) {
        const Node& n = s.g.nodes[id];
        if (n.kind == Node::Fold) return n.player == me ? -n.paid[me] : n.paid[1 - me];
        if (n.kind == Node::Showdown) return Game::compare(card[me], card[1 - me], n.pub) * n.paid[me];
        if (n.kind == Node::Chance) return pass(n.next[pub], me, card, pub);
        ++visits;
        int i = card[n.player]; auto p = s.current(id, i);
        if (n.player != me) {
            double u = std::uniform_real_distribution<>()(rng); size_t a = 0;
            while (a + 1 < n.next.size() && u >= p[a]) u -= p[a++];
            for (size_t b = 0; b < n.next.size(); ++b) s.total[id][i][b] += p[b];
            return pass(n.next[a], me, card, pub);
        }
        std::array<double, 3> x{}; double v = 0;
        for (size_t a = 0; a < n.next.size(); ++a) v += p[a] * (x[a] = pass(n.next[a], me, card, pub));
        for (size_t a = 0; a < n.next.size(); ++a) s.regret[id][i][a] += x[a] - v;
        return v;
    }
};
