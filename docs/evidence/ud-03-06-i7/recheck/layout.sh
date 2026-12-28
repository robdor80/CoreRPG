#!/usr/bin/env bash
# Run from the repository root with GCC after configuring the dev preset.
set -eu
baseline=10bd5018fddcff0311e31c37b7acac0ea463f750
candidate=c3f746bff7b875b327de164930bd3ea194f620cd
scratch=$(mktemp -d)
cat > "$scratch/shape.cpp" <<'CPP'
#include <corerpg/psychology.hpp>
#include <corerpg/campaign_persistence.hpp>
#include <cstdio>
#include <type_traits>
using namespace corerpg;
static_assert(std::is_same_v<decltype(&AgendaCommitmentStep::set_batch),
    void (AgendaCommitmentStep::*)(production::Batch)>);
#define SHOW(T) std::printf("%-26s %zu %zu\n", #T, sizeof(T), alignof(T))
int main() {
    SHOW(production::Batch);
    SHOW(AgendaCommitmentStep);
    SHOW(AgendaRequest);
    SHOW(AgendaRecord);
    SHOW(Timeline);
    SHOW(CampaignArchiveSnapshot);
    SHOW(CampaignPersistence);
    SHOW(psych::Campaign);
    SHOW(psych::Migration);
    SHOW(psych::Policy);
}
CPP
for rev in "$baseline" "$candidate"
do
    mkdir "$scratch/$rev"
    git archive "$rev" include | tar -x -C "$scratch/$rev"
    g++ -std=c++20 -I"$scratch/$rev/include" -Ibuild/dev/generated "$scratch/shape.cpp" -o "$scratch/layout"
    echo "$rev"
    "$scratch/layout" | tee "$scratch/$rev.txt"
done
cmp "$scratch/$baseline.txt" "$scratch/$candidate.txt"
echo "Selected sizes, alignments and setter signature match on this platform"
