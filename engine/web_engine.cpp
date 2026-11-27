#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

extern "C" void choose_extended_batch(const int8_t*, int, const float*, int, int, int, int,
                                      int, int, int*, int*);

namespace {
constexpr int size = 15;
constexpr int points = size * size;
constexpr int channels = 32;
constexpr int blocks = 5;
constexpr int weights_count = 93121;

std::array<int8_t, points> board;
std::array<float, weights_count> weights;
std::array<float, 2 * points> input;
std::array<float, channels * points> features, hidden, residual;
std::array<float, points> prior;

template<int inputs>
const float* conv3(const float* src, float* dst, const float* parameters) {
    const float* bias = parameters + channels * inputs * 9;
    for (int out = 0; out < channels; ++out) {
        float* result = dst + out * points;
        std::fill_n(result, points, bias[out]);
        for (int in = 0; in < inputs; ++in) {
            const float* grid = src + in * points;
            const float* kernel = parameters + (out * inputs + in) * 9;
            for (int dy = -1; dy <= 1; ++dy) {
                const int ymin = std::max(0, -dy);
                const int ymax = std::min(size, size - dy);
                for (int dx = -1; dx <= 1; ++dx) {
                    const int xmin = std::max(0, -dx);
                    const int xmax = std::min(size, size - dx);
                    const float weight = kernel[(dy + 1) * 3 + dx + 1];
                    for (int y = ymin; y < ymax; ++y) {
                        const float* origin = grid + (y + dy) * size;
                        float* row = result + y * size;
                        for (int x = xmin; x < xmax; ++x) row[x] += weight * origin[x + dx];
                    }
                }
            }
        }
    }
    return bias + channels;
}

void relu(float* values) {
    for (int i = 0; i < channels * points; ++i) values[i] = std::max(0.0f, values[i]);
}
}  // namespace

extern "C" {
int8_t* alphameow_board() { return board.data(); }
float* alphameow_weights() { return weights.data(); }
int alphameow_weights_count() { return weights_count; }
const float* alphameow_scores() { return prior.data(); }

int alphameow_play(int player) {
    if (player != 1 && player != -1) return -1;
    for (int p = 0; p < points; ++p) {
        if (board[p] != 0 && board[p] != 1 && board[p] != -1) return -1;
        input[p] = board[p] == player;
        input[points + p] = board[p] == -player;
    }

    const float* parameters = conv3<2>(input.data(), features.data(), weights.data());
    relu(features.data());
    for (int block = 0; block < blocks; ++block) {
        parameters = conv3<channels>(features.data(), hidden.data(), parameters);
        relu(hidden.data());
        parameters = conv3<channels>(hidden.data(), residual.data(), parameters);
        for (int i = 0; i < channels * points; ++i)
            features[i] = std::max(0.0f, features[i] + residual[i]);
    }

    float maximum = -1e9f;
    for (int p = 0; p < points; ++p) {
        float score = parameters[channels];
        for (int c = 0; c < channels; ++c) score += parameters[c] * features[c * points + p];
        prior[p] = board[p] == 0 ? score : -1e9f;
        maximum = std::max(maximum, prior[p]);
    }
    if (maximum == -1e9f) return -1;
    float sum = 0.0f;
    for (int p = 0; p < points; ++p) {
        prior[p] = board[p] == 0 ? std::exp(prior[p] - maximum) : 0.0f;
        sum += prior[p];
    }
    for (float& score : prior) score /= sum;

    if (std::all_of(board.begin(), board.end(), [](int8_t cell) { return cell == 0; })) {
        return points / 2;
    }

    int move = -1;
    int depth = 0;
    choose_extended_batch(board.data(), player, prior.data(), 1, 11, 9, 18,
                          130000, 140, &move, &depth);
    return move >= 0 && move < points && board[move] == 0 ? move : -1;
}
}
