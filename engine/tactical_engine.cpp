#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr int board_size = 15;
constexpr int points = board_size * board_size;
constexpr int mate = 1000000;
constexpr int max_windows = 1100;

struct Window {
    std::array<int, 6> cell{};
    int length = 0;
};

struct Touch {
    int window;
    unsigned bit;
};

struct Geometry {
    std::vector<Window> windows;
    std::array<std::vector<Touch>, points> touching;
    std::array<std::vector<int>, points> neighbors;

    Geometry() {
        constexpr int directions[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
        for (int p = 0; p < points; ++p) {
            const int y = p / board_size;
            const int x = p % board_size;
            for (const auto& d : directions) {
                for (int length : {5, 6}) {
                    const int ey = y + (length - 1) * d[0];
                    const int ex = x + (length - 1) * d[1];
                    if (ey < 0 || ey >= board_size || ex < 0 || ex >= board_size) continue;
                    Window next;
                    next.length = length;
                    for (int j = 0; j < length; ++j) {
                        const int q = (y + j * d[0]) * board_size + x + j * d[1];
                        next.cell[j] = q;
                        touching[q].push_back({static_cast<int>(windows.size()), 1U << j});
                    }
                    windows.push_back(next);
                }
            }
            for (int dy = -2; dy <= 2; ++dy) {
                for (int dx = -2; dx <= 2; ++dx) {
                    if ((!dy && !dx) || y + dy < 0 || y + dy >= board_size
                        || x + dx < 0 || x + dx >= board_size) continue;
                    neighbors[p].push_back((y + dy) * board_size + x + dx);
                }
            }
        }
    }
};

const Geometry geometry;

int bits(unsigned mask) {
    return __builtin_popcount(mask);
}

struct State {
    std::array<int, points> cells{};
    std::array<int, points> near{};
    std::array<std::array<unsigned char, max_windows>, 2> masks{};
    std::array<std::array<int, points>, 2> wins{};
    std::array<int, 2> win_count{};
    int balance = 0;
    int filled = 0;

    State(const int8_t* board) {
        cells.fill(-1);
        for (int p = 0; p < points; ++p) {
            if (board[p] != 0) put(p, board[p] == 1 ? 0 : 1);
        }
    }

    void account(int id, int sign) {
        const auto& window = geometry.windows[id];
        const unsigned a = masks[0][id];
        const unsigned b = masks[1][id];
        if (a && b) return;
        const int side = b ? 1 : 0;
        const unsigned own = a | b;
        const int stones = bits(own);
        if (window.length == 5) {
            constexpr int value[6] = {0, 1, 7, 30, 135, 5000};
            balance += sign * (side ? -1 : 1) * value[stones];
            if (stones == 4) {
                const int point = window.cell[__builtin_ctz(31U ^ own)];
                const bool before = wins[side][point] != 0;
                wins[side][point] += sign;
                win_count[side] += (wins[side][point] != 0) - before;
            }
        } else if ((own & 33U) == 0) {
            constexpr int open_value[5] = {0, 0, 4, 75, 280};
            balance += sign * (side ? -1 : 1) * open_value[stones];
        }
    }

    void change(int point, int side, int sign) {
        for (const auto& touch : geometry.touching[point]) {
            account(touch.window, -1);
            masks[side][touch.window] ^= touch.bit;
            account(touch.window, 1);
        }
        for (int neighbor : geometry.neighbors[point]) near[neighbor] += sign;
        filled += sign;
    }

    void put(int point, int side) {
        cells[point] = side;
        change(point, side, 1);
    }

    void undo(int point, int side) {
        change(point, side, -1);
        cells[point] = -1;
    }

    int first_win(int side) const {
        for (int p = 0; p < points; ++p) {
            if (wins[side][p]) return p;
        }
        return -1;
    }
};

struct Pattern {
    int quiet = 0;
    int finishes = 0;
    int open_threes = 0;
    int first_finish = -1;

    int urgency() const {
        return quiet + 42 * open_threes + (open_threes >= 2 ? 65 : 0) +
               (finishes >= 2 ? 2400 : 165 * finishes);
    }
};

Pattern inspect(const State& state, int p, int side) {
    Pattern result;
    for (const auto& touch : geometry.touching[p]) {
        if (state.masks[1 - side][touch.window]) continue;
        const unsigned own = state.masks[side][touch.window];
        const int count = bits(own);
        const auto& window = geometry.windows[touch.window];
        if (window.length == 5) {
            constexpr int placement[6] = {0, 2, 8, 24, 1600, 0};
            result.quiet += placement[count];
            if (count == 3) {
                const int finish = window.cell[__builtin_ctz(31U ^ (own | touch.bit))];
                if (result.first_finish < 0) {
                    result.first_finish = finish;
                    result.finishes = 1;
                } else if (result.first_finish != finish) {
                    result.finishes = 2;
                }
            }
        } else if (count == 2 && ((own | touch.bit) & 33U) == 0) {
            ++result.open_threes;
        }
    }
    return result;
}

struct Move {
    int point;
    int priority;
    int finishes;
};

std::vector<Move> candidates(const State& state, int side, int limit, const float* prior, int prior_weight) {
    if (state.win_count[side]) return {{state.first_win(side), mate, 0}};
    if (state.win_count[1 - side] == 1) {
        const int forced = state.first_win(1 - side);
        return {{forced, mate / 2, inspect(state, forced, side).finishes}};
    }
    std::vector<Move> ordered;
    ordered.reserve(100);
    for (int p = 0; p < points; ++p) {
        if (state.cells[p] >= 0 || (state.near[p] == 0 && (!prior || prior[p] < .01))) continue;
        const Pattern mine = inspect(state, p, side);
        const Pattern theirs = inspect(state, p, 1 - side);
        int priority = mine.urgency() + (theirs.urgency() * 9) / 10;
        if (prior) priority += static_cast<int>(prior_weight * std::log(std::max(1.e-12f, prior[p])));
        const int center_distance = std::abs(p / board_size - 7) + std::abs(p % board_size - 7);
        ordered.push_back({p, priority - center_distance, mine.finishes});
    }
    const auto compare = [](const Move& a, const Move& b) {
        return a.priority != b.priority ? a.priority > b.priority : a.point < b.point;
    };
    const auto count = std::min<std::size_t>(limit, ordered.size());
    std::partial_sort(ordered.begin(), ordered.begin() + count, ordered.end(), compare);
    ordered.resize(count);
    return ordered;
}

int prove_fours(State& state, int attacker, int depth, int& budget) {
    if (budget <= 0 || depth == 0) return -1;
    --budget;
    if (state.win_count[attacker]) return state.first_win(attacker);
    if (state.win_count[1 - attacker] > 1) return -1;
    const int required = state.first_win(1 - attacker);
    for (int p = 0; p < points && budget > 0; ++p) {
        if (state.cells[p] >= 0 || state.near[p] == 0 || (required >= 0 && p != required)) continue;
        const auto attack = inspect(state, p, attacker);
        if (attack.finishes == 0) continue;
        if (attack.finishes >= 2) return p;
        state.put(p, attacker);
        state.put(attack.first_finish, 1 - attacker);
        const int result = prove_fours(state, attacker, depth - 1, budget);
        state.undo(attack.first_finish, 1 - attacker);
        state.undo(p, attacker);
        if (result >= 0) return p;
    }
    return -1;
}

bool open_four_defenses(const State& state, int point, int attacker,
                        std::array<bool, points>& defenses) {
    bool found = false;
    for (const auto& touch : geometry.touching[point]) {
        const auto& window = geometry.windows[touch.window];
        if (window.length != 6 || state.masks[1 - attacker][touch.window]) continue;
        const unsigned own = state.masks[attacker][touch.window];
        if ((own & 33U) || bits(own) != 3) continue;
        defenses[window.cell[0]] = true;
        defenses[window.cell[5]] = true;
        defenses[window.cell[__builtin_ctz(30U ^ own)]] = true;
        found = true;
    }
    return found;
}

bool creates_four(const State& state, int point, int side) {
    for (const auto& touch : geometry.touching[point]) {
        if (geometry.windows[touch.window].length == 5 &&
            !state.masks[1 - side][touch.window] && bits(state.masks[side][touch.window]) == 3)
            return true;
    }
    return false;
}

int prove_threats(State& state, int attacker, int depth, int& budget) {
    if (state.win_count[attacker]) return state.first_win(attacker);
    const int defender = 1 - attacker;
    if (depth == 0 || budget <= 0 || state.win_count[defender] > 1) return -1;
    --budget;
    const int required = state.first_win(defender);
    struct Threat {
        int point;
        int priority;
        int forced_reply;
    };
    std::vector<Threat> threats;
    for (int point = 0; point < points; ++point) {
        if (state.cells[point] >= 0 || state.near[point] == 0 || (required >= 0 && point != required)) continue;
        const Pattern attack = inspect(state, point, attacker);
        if (attack.finishes >= 2) return point;
        if (attack.finishes || attack.open_threes)
            threats.push_back({point, attack.urgency(), attack.first_finish});
    }
    std::stable_sort(threats.begin(), threats.end(), [](const Threat& a, const Threat& b) {
        return a.priority > b.priority;
    });
    for (const auto& threat : threats) {
        if (budget <= 0) break;
        --budget;
        state.put(threat.point, attacker);
        bool forced_win = false;
        if (threat.forced_reply >= 0) {
            const int reply = threat.forced_reply;
            state.put(reply, defender);
            forced_win = prove_threats(state, attacker, depth - 1, budget) >= 0;
            state.undo(reply, defender);
        } else {
            std::array<bool, points> direct_defenses{};
            forced_win = open_four_defenses(state, threat.point, attacker, direct_defenses);
            for (int reply = 0; forced_win && reply < points; ++reply) {
                if (state.cells[reply] >= 0) continue;
                // Elsewhere the attacker can make an open four, unless the defender creates a counterfour.
                if (!direct_defenses[reply] && !creates_four(state, reply, defender)) continue;
                state.put(reply, defender);
                forced_win = prove_threats(state, attacker, depth - 1, budget) >= 0;
                state.undo(reply, defender);
            }
        }
        state.undo(threat.point, attacker);
        if (forced_win) return threat.point;
    }
    return -1;
}

struct Search {
    int remaining;
    int width;
    bool exhausted = false;

    int evaluate(const State& state, int side) const {
        return side == 0 ? state.balance : -state.balance;
    }

    int negamax(State& state, int side, int depth, int alpha, int beta, int ply, int extensions) {
        if (--remaining < 0) {
            exhausted = true;
            return evaluate(state, side);
        }
        if (state.win_count[side]) return mate - ply;
        if (state.win_count[1 - side] >= 2) return -mate + ply + 1;
        if (state.filled == points) return 0;
        if (depth <= 0 && (state.win_count[1 - side] != 1 || extensions <= 0))
            return evaluate(state, side);
        auto moves = candidates(state, side, ply <= 1 ? width : std::max(4, width - 2), nullptr, 0);
        if (moves.empty()) return evaluate(state, side);
        const bool extend = depth <= 0;
        int best = -mate;
        for (const auto& move : moves) {
            if (move.finishes >= 2) return mate - ply - 2;
            state.put(move.point, side);
            const int value = -negamax(state, 1 - side, extend ? depth : depth - 1,
                                       -beta, -alpha, ply + 1, extensions - extend);
            state.undo(move.point, side);
            if (exhausted) return value;
            best = std::max(best, value);
            alpha = std::max(alpha, value);
            if (alpha >= beta) break;
        }
        return best;
    }
};

int fallback(const State& state, const float* prior) {
    int choice = -1;
    for (int p = 0; p < points; ++p) {
        if (state.cells[p] < 0 && (choice < 0 || prior[p] > prior[choice])) choice = p;
    }
    return choice;
}

}  // namespace

#ifdef _WIN32
#define SEARCH_API __declspec(dllexport)
#else
#define SEARCH_API __attribute__((visibility("default")))
#endif

static int choose_move_impl(const int8_t* board, int player, const float* prior,
                            int max_depth, int width, int prior_weight, int max_nodes,
                            int threat_nodes, int* completed_depth) {
    State state(board);
    if (completed_depth) *completed_depth = 0;
    const int side = player == 1 ? 0 : 1;
    if (state.win_count[side]) {
        int best = state.first_win(side);
        for (int p = best + 1; p < points; ++p) {
            if (state.wins[side][p] && prior[p] > prior[best]) best = p;
        }
        return best;
    }
    if (state.win_count[1 - side]) return state.first_win(1 - side);
    if (state.filled < 4 || state.filled == points) return fallback(state, prior);
    int proof_budget = 600;
    const int forced = prove_fours(state, side, 6, proof_budget);
    if (forced >= 0) return forced;
    if (threat_nodes > 0) {
        int budget = threat_nodes;
        const int threat_win = prove_threats(state, side, 4, budget);
        if (threat_win >= 0) return threat_win;
    }
    auto moves = candidates(state, side, width + 2, prior, prior_weight);
    if (moves.empty()) return fallback(state, prior);
    std::array<bool, points> proven_loss{};
    for (const auto& move : moves) {
        state.put(move.point, side);
        int budget = 110;
        proven_loss[move.point] = prove_fours(state, 1 - side, 5, budget) >= 0;
        if (!proven_loss[move.point] && threat_nodes > 0) {
            budget = threat_nodes / 5;
            proven_loss[move.point] = prove_threats(state, 1 - side, 3, budget) >= 0;
        }
        state.undo(move.point, side);
    }
    bool any_safe = std::any_of(moves.begin(), moves.end(), [&](const Move& move) {
        return !proven_loss[move.point];
    });
    if (!any_safe) {
        const auto extra = candidates(state, side, width * 3, prior, prior_weight);
        for (const auto& move : extra) {
            if (proven_loss[move.point]) continue;
            state.put(move.point, side);
            int budget = 150;
            bool unsafe = prove_fours(state, 1 - side, 5, budget) >= 0;
            if (!unsafe && threat_nodes > 0) {
                budget = threat_nodes / 5;
                unsafe = prove_threats(state, 1 - side, 3, budget) >= 0;
            }
            state.undo(move.point, side);
            if (!unsafe) {
                moves.push_back(move);
                any_safe = true;
                if (moves.size() >= static_cast<std::size_t>(width + 8)) break;
            }
        }
    }
    Search search{max_nodes, width};
    int choice = moves.front().point;
    for (int depth = 2; depth <= max_depth; ++depth) {
        int best = -2 * mate;
        int next_choice = choice;
        for (const auto& move : moves) {
            if (any_safe && proven_loss[move.point]) continue;
            const int bonus = static_cast<int>(prior_weight * std::log(std::max(1.e-12f, prior[move.point])));
            state.put(move.point, side);
            const int threshold = std::max(-mate, std::min(mate, best - bonus));
            const int raw = -search.negamax(state, 1 - side, depth - 1, -mate, -threshold, 1, 4);
            state.undo(move.point, side);
            if (search.exhausted) break;
            const int value = raw + bonus;
            if (value > best) {
                best = value;
                next_choice = move.point;
            }
        }
        if (search.exhausted) break;
        choice = next_choice;
        if (completed_depth) *completed_depth = depth;
        if (best > mate / 2) break;
        const auto ordering = std::find_if(moves.begin(), moves.end(), [&](const Move& move) {
            return move.point == choice;
        });
        if (ordering != moves.end()) std::rotate(moves.begin(), ordering, ordering + 1);
    }
    return choice;
}

extern "C" SEARCH_API int choose_move(const int8_t* board, int player, const float* prior,
                                      int max_depth, int width, int prior_weight, int max_nodes) {
    return choose_move_impl(board, player, prior, max_depth, width, prior_weight, max_nodes, 0, nullptr);
}

extern "C" SEARCH_API void choose_extended_batch(const int8_t* boards, int player, const float* priors,
                                                 int count, int max_depth, int width, int prior_weight,
                                                 int max_nodes, int threat_nodes, int* moves, int* depths) {
    for (int i = 0; i < count; ++i) {
        moves[i] = choose_move_impl(boards + i * points, player, priors + i * points,
                                    max_depth, width, prior_weight, max_nodes, threat_nodes, depths + i);
    }
}

extern "C" SEARCH_API int find_forcing_move(const int8_t* board, int player, int depth, int budget) {
    State state(board);
    return prove_threats(state, player == 1 ? 0 : 1, depth, budget);
}

extern "C" SEARCH_API void choose_batch(const int8_t* boards, int player, const float* priors,
                                       int count, int max_depth, int width, int prior_weight, int max_nodes,
                                       int* moves) {
    for (int i = 0; i < count; ++i) {
        moves[i] = choose_move(boards + i * points, player, priors + i * points,
                               max_depth, width, prior_weight, max_nodes);
    }
}
