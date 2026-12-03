#include "fixtures/procedural_composition_fixture.hpp"

#include <gtest/gtest.h>

namespace {
using namespace composition_fixture;

TEST(ProceduralComposition, MatchingUsesCapacityEligibilityAndIndependentFlowOracle) {
    for (const bool scarce : {false, true}) {
        const auto& plan = canonical(scarce);
        const auto housing_flow = flow_oracle(plan.grades, plan.homes);
        const auto job_flow = flow_oracle(plan.grades, plan.jobs);
        if (!scarce) {
            EXPECT_EQ(housing_flow, 90U);
            EXPECT_EQ(job_flow, 100U);
            EXPECT_LT(plan.housing.greedy, housing_flow);
            EXPECT_LT(plan.employment.greedy, job_flow);
        } else {
            EXPECT_EQ(housing_flow, 54U);
            EXPECT_EQ(job_flow, 70U);
        }
        const auto check = [&](const Assignment& assignments, std::span<const Vacancy> sites, unsigned optimum) {
            std::vector<unsigned> occupied(sites.size());
            unsigned assigned = 0;
            ASSERT_EQ(assignments.site.size(), population);
            for (std::size_t p = 0; p < assignments.site.size(); ++p) {
                const auto site = assignments.site[p];
                if (site == missing) continue;
                ASSERT_LT(site, sites.size());
                EXPECT_TRUE(eligible(plan.grades[p], sites[site]));
                EXPECT_LE(++occupied[site], sites[site].places);
                ++assigned;
            }
            EXPECT_EQ(assigned, optimum);
        };
        check(plan.housing, plan.homes, housing_flow);
        check(plan.employment, plan.jobs, job_flow);
    }
}

TEST(ProceduralComposition, ValidatesEveryPrefixAndMatchesAcrossIndependentVisitOrders) {
    for (const bool scarce : {false, true}) {
        CompositionRun first{scarce};
        const auto sorted = order(first.plan);
        ASSERT_TRUE(sorted);
        for (const auto i : *sorted) {
            ASSERT_EQ(first.admit(first.plan.units[i]).status, StateStatus::ok) << first.plan.units[i].key;
            ASSERT_TRUE(verify_prefix(first.plan, first.core.world)) << first.plan.units[i].key;
        }
        const auto totals = verify_prefix(first.plan, first.core.world);
        ASSERT_TRUE(totals);
        EXPECT_EQ(totals->people, population);
        EXPECT_EQ(totals->current_stock, source_stock);
        EXPECT_EQ(population - totals->housed, scarce ? 66U : 30U);
        EXPECT_EQ(population - totals->employed, scarce ? 50U : 20U);
        EXPECT_EQ(totals->present_capacity - totals->housed, scarce ? 6U : 0U);
        EXPECT_EQ(totals->open_jobs - totals->employed, scarce ? 10U : 0U);

        CompositionRun again{scarce};
        ASSERT_EQ(again.publish(again.plan), StateStatus::ok);
        EXPECT_EQ(again.core.save().bytes, first.core.save().bytes);

        CompositionRun inverse{scarce};
        ASSERT_EQ(inverse.publish(inverse.plan, true), StateStatus::ok);
        ASSERT_TRUE(verify_prefix(inverse.plan, inverse.core.world));
        bool differs = false;
        for (const auto& node : first.plan.nodes) {
            const auto a = TypedState::origin(first.core.world, node.key);
            const auto b = TypedState::origin(inverse.core.world, node.key);
            ASSERT_TRUE(a && b);
            EXPECT_EQ(a->identity.recipe, b->identity.recipe);
            EXPECT_TRUE(std::ranges::equal(a->payload, b->payload));
            differs |= a->identity.entity != b->identity.entity;
        }
        EXPECT_TRUE(differs);
    }
}

TEST(ProceduralComposition, InvalidPlansAreRejectedBeforeAnyEmission) {
    for (unsigned scenario = 0; scenario < 6; ++scenario) {
        CompositionRun run{false};
        auto invalid = run.plan;
        switch (scenario) {
        case 0: invalid.units[0].dependencies.push_back(1); break;
        case 1: invalid.units[1].key = invalid.units[2].key; break;
        case 2: invalid.nodes.back().key = invalid.nodes[0].key; break;
        case 3: invalid.units.back().dependencies.push_back(invalid.units.size()); break;
        case 4: invalid.units[2].members.insert(invalid.units[2].members.end(),
                    invalid.units[3].members.begin(), invalid.units[3].members.end()); break;
        case 5: invalid.units.back().dependencies.pop_back(); break;
        }
        SCOPED_TRACE(scenario);
        const auto before = run.core.save().bytes;
        EXPECT_EQ(run.publish(invalid), StateStatus::noncanonical);
        EXPECT_EQ(run.core.save().bytes, before);
    }
}

TEST(ProceduralComposition, LateDenialAndForgedCapacityLeaveAResumablePrefix) {
    CompositionRun run{false};
    const auto sorted = order(run.plan);
    ASSERT_TRUE(sorted);
    for (const auto i : std::span{*sorted}.first(5)) {
        ASSERT_EQ(run.admit(run.plan.units[i]).status, StateStatus::ok);
    }
    const auto before = run.core.save().bytes;
    ASSERT_TRUE(verify_prefix(run.plan, run.core.world));
    ASSERT_EQ(run.admit(run.plan.units[(*sorted)[5]], true).status, StateStatus::domain_rejected);
    EXPECT_EQ(run.core.save().bytes, before);

    const auto key = *ProceduralKey::parse("test.pack", "region/composition", "household", "unit/9000");
    const std::array props{AdmissionProperty{capacity,
        AdmissionScalar{ScalarValue{UnsignedValue{UnsignedInteger{90U}, {}}}}}};
    const std::array forged{AdmissionCandidate{key, run.core.site_recipe, OriginKind::procedural,
        run.core.outpost, household, Lifecycle::active, props, {}, {}}};
    const std::array scope{root_id};
    EXPECT_EQ(TypedState::admit(run.core.world, run.core.request(forged, root_id, scope),
        run.core.trusted()).status, StateStatus::domain_rejected);
    EXPECT_EQ(run.core.save().bytes, before);

    CompositionRun fresh{false};
    ASSERT_TRUE(fresh.restore(before));
    ASSERT_TRUE(verify_prefix(fresh.plan, fresh.core.world));
    ASSERT_EQ(fresh.publish(fresh.plan), StateStatus::ok);
    CompositionRun control{false};
    ASSERT_EQ(control.publish(control.plan), StateStatus::ok);
    EXPECT_EQ(control.core.save().bytes, fresh.core.save().bytes);
    const auto complete = fresh.core.save().bytes;
    EXPECT_EQ(fresh.publish(fresh.plan), StateStatus::ok);
    EXPECT_EQ(fresh.core.save().bytes, complete);
}

} // namespace
