#pragma once

#include "profile.hpp"

namespace validation_profile {
inline thread_local std::uint64_t queries{};
inline thread_local std::uint64_t anchors{};
inline thread_local composite_profile::Measurement* batch{};
inline thread_local composite_profile::Measurement* index_phase{};
inline thread_local composite_profile::Measurement index_construction{}, index_reconstruction{}, index_update{};
inline thread_local std::uint64_t rebuilds{};

class IndexCost {
public:
    explicit IndexCost(composite_profile::Measurement& measurement)
        : measurement_{measurement}, previous_{index_phase}, start_{composite_profile::Clock::now()} {
        index_phase = &measurement;
    }

    ~IndexCost() {
        measurement_.ns += composite_profile::nanos(composite_profile::Clock::now() - start_);
        index_phase = previous_;
    }

private:
    composite_profile::Measurement& measurement_;
    composite_profile::Measurement* previous_;
    composite_profile::Clock::time_point start_;
};
}
