#pragma once

// Read-only host tensor statistics. No prompt text or tensor values are logged.
#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <limits>
#include "core/tensor.hpp"
#include "core/util.h"

inline void log_krea2_tensor_stats(const char * label, const sd::Tensor<float>& tensor) {
    if (tensor.empty()) {
        LOG_INFO("KREA2_PROBE %s empty=1", label);
        return;
    }
    double sum = 0.0;
    double abs_sum = 0.0;
    float min_value = std::numeric_limits<float>::infinity();
    float max_value = -std::numeric_limits<float>::infinity();
    int64_t finite = 0;
    int64_t nan = 0;
    int64_t inf = 0;
    int64_t zero = 0;
    for (int64_t i = 0; i < tensor.numel(); ++i) {
        const float value = tensor.data()[i];
        if (std::isnan(value)) {
            ++nan;
            continue;
        }
        if (!std::isfinite(value)) {
            ++inf;
            continue;
        }
        ++finite;
        sum += value;
        abs_sum += std::fabs(value);
        min_value = std::min(min_value, value);
        max_value = std::max(max_value, value);
        if (value == 0.0f) ++zero;
    }
    const double denom = finite > 0 ? static_cast<double>(finite) : 1.0;
    LOG_INFO("KREA2_PROBE %s shape=%s n=%" PRId64 " finite=%" PRId64
             " nan=%" PRId64 " inf=%" PRId64 " zero=%" PRId64
             " min=%.9g max=%.9g mean=%.9g absmean=%.9g",
             label, sd::tensor_shape_to_string(tensor.shape()).c_str(), tensor.numel(),
             finite, nan, inf, zero,
             finite > 0 ? min_value : 0.0f, finite > 0 ? max_value : 0.0f,
             sum / denom, abs_sum / denom);
}

