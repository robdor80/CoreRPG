#include "fixtures/agenda_i3_fixture.hpp"
#include "fixtures/temporal_reference.hpp"
#include "allocation_metrics.hpp"

#include <algorithm>
#include <charconv>
#include <ctime>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace agenda_fixture;
using composite_profile::Clock;
using composite_profile::nanos;

constexpr std::size_t batch = 64;
constexpr std::size_t warmup = 4;
constexpr std::uint64_t seed = 3401;
constexpr std::uint64_t day = 1440;

void require(bool result, std::string_view message) {
    if (!result) throw std::runtime_error(std::string(message));
}

std::uint64_t cpu_ns() {
    timespec elapsed{};
    require(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &elapsed) == 0, "thread clock");
    return static_cast<std::uint64_t>(elapsed.tv_sec) * 1'000'000'000ULL + elapsed.tv_nsec;
}

struct Sample {
    composite_profile::Measurement cost;
    std::uint64_t cpu{};
};

template<class Run>
Sample measure(const Run& run) {
    Sample sample;
    validation_profile::batch = &sample.cost;
    const auto cpu_start = cpu_ns();
    const auto start = Clock::now();
    run();
    sample.cost.ns = nanos(Clock::now() - start);
    sample.cpu = cpu_ns() - cpu_start;
    validation_profile::batch = nullptr;
    return sample;
}

std::uint64_t rss() {
    std::ifstream status{"/proc/self/status"};
    std::string line;
    while (std::getline(status, line)) {
        if (!line.starts_with("VmRSS:")) continue;
        const auto digit = line.find_first_of("0123456789");
        std::uint64_t bytes{};
        if (digit != std::string::npos) std::from_chars(line.data() + digit, line.data() + line.size(), bytes);
        return bytes;
    }
    return 0;
}

struct Digest {
    std::uint64_t value{14695981039346656037ULL};
    void add(std::uint64_t word) {
        for (unsigned byte = 0; byte < 8; ++byte) {
            value ^= word & 255U;
            value *= 1099511628211ULL;
            word >>= 8U;
        }
    }
    void crossing(std::uint64_t tick, std::size_t slot, std::int64_t threshold,
                  std::int64_t value_at_tick, bool rising) {
        add(tick);
        add(slot);
        add(static_cast<std::uint64_t>(threshold));
        add(static_cast<std::uint64_t>(value_at_tick));
        add(rising);
    }
    void emit() const { std::cerr << "temporal_digest=" << value << '\n'; }
};

struct Work {
    std::uint64_t units{}, events{}, evaluated{}, invalidated{}, pending{}, pauses{}, ticks{};
};

struct Context {
    std::size_t population{}, enabled{}, subscriptions{}, archive{};
};

void emit(std::size_t sample, std::string_view phase, const Sample& measured, const Work& work,
          const Context& context, bool emit_rss = true) {
    std::cout << sample << ',' << phase << ',' << measured.cost.ns << ',' << measured.cpu << ','
              << measured.cost.allocations << ',' << measured.cost.requested_bytes << ',' << (emit_rss ? rss() : 0) << ','
              << work.units << ',' << work.events << ',' << work.evaluated << ',' << work.invalidated << ','
              << work.pending << ',' << work.pauses << ',' << work.ticks << ',' << context.population << ','
              << context.enabled << ',' << context.subscriptions << ',' << context.archive << '\n';
}

struct Scenario {
    std::size_t active{}, dirty{};
    std::uint64_t ticks{batch};
    bool burst{}, restore{}, disabled{}, far{}, invalidate{};
};

Scenario scenario(std::string_view name, std::size_t enrolled) {
    if (name == "empty") return {};
    if (name == "sparse") return {.active = 4};
    if (name == "ordinary") return {.active = 64};
    if (name == "dense") return {.active = 256};
    if (name == "burst") return {.active = 1024, .burst = true};
    if (name == "dirty0") return {.invalidate = true};
    if (name == "dirty1") return {.dirty = enrolled / 100, .invalidate = true};
    if (name == "dirty10") return {.dirty = enrolled / 10, .invalidate = true};
    if (name == "dirty100") return {.dirty = enrolled, .invalidate = true};
    if (name == "disabled") return {.disabled = true};
    if (name == "day") return {.ticks = day, .far = true};
    if (name == "month") return {.ticks = 30 * day, .far = true};
    if (name == "year") return {.ticks = 365 * day, .far = true};
    if (name == "restore") return {.active = 64, .burst = true, .restore = true};
    throw std::runtime_error("unknown scenario");
}

TemporalEnrollment row(std::size_t index, Scenario config) {
    using namespace composite_fixture;
    const auto owner = index < 3 ? std::array{actor, policy, first}[index] : EntityId{index + 2};
    const bool active = index < config.active;
    const auto threshold = config.burst ? std::int64_t{32} : static_cast<std::int64_t>(index % batch + 1);
    auto result = active ? temporal_row(owner, 1, 0, 1, 0, batch, {threshold}, {31})
        : config.far ? temporal_row(owner, 1, 0, 1, 0, INT64_MAX, {INT64_MAX})
        : temporal_row(owner, 1, 0, 0, 0, batch, {}, index < config.dirty ? TemporalDependencies{31}
                                                                          : TemporalDependencies{});
    result.rule.enabled = !config.disabled;
    return result;
}

void reference(std::size_t enrolled, Scenario setup, std::size_t samples) {
    require(setup.ticks <= day && !setup.restore, "reference horizon");
    temporal_reference::Clock clock;
    Digest digest;
    clock.instances.reserve(enrolled);
    std::vector<std::uint64_t> subscriptions;
    subscriptions.reserve(enrolled);
    Context context{enrolled, setup.disabled ? 0 : enrolled};
    emit(0, "baseline", {}, {}, context);
    const auto init = measure([&] {
        for (std::size_t i = 0; i < enrolled; ++i) {
            const auto entry = row(i, setup);
            const auto& rule = entry.rule;
            subscriptions.push_back(entry.dependencies.front());
            clock.instances.push_back({entry.value, rule.rate, rule.minimum, rule.maximum, rule.enabled,
                {rule.thresholds.begin(), rule.thresholds.begin() + rule.threshold_count}});
        }
    });
    emit(0, "initialize", init, {}, context);
    for (std::size_t i = 0; i < samples + warmup; ++i) {
        const auto through = clock.tick + setup.ticks;
        const auto advance = measure([&] { clock.advance(through); });
        require(clock.crossings.size() == setup.active, "reference crossing count");
        if (i >= warmup) emit(i - warmup, "advance", advance,
            {setup.active, setup.active, context.enabled * setup.ticks, 0, 0, 0, setup.ticks}, context, false);
        for (const auto& event : clock.crossings)
            digest.crossing(event.tick, event.instance, clock.instances[event.instance].thresholds[event.threshold],
                            event.value, event.up);
        clock.crossings.clear();
        const auto rate = i % 2 == 0 ? -1 : 1;
        const auto changed = std::max(setup.dirty, setup.active);
        if (setup.invalidate || setup.active) {
            const auto invalidation = measure([&] {
                // Reference resolution sweeps all enrolled subscriptions.
                for (std::size_t member = 0; member < enrolled; ++member)
                    if (subscriptions[member] == 31) clock.change(member, rate, 0, batch);
            });
            if (i >= warmup) emit(i - warmup, "invalidate", invalidation,
                {1, 1, enrolled, changed, 0, 0, 0}, context, false);
        }
    }
    for (const auto& entry : clock.instances) digest.add(static_cast<std::uint64_t>(entry.value));
    digest.emit();
}

void integrated(std::size_t enrolled, bool indexed, Scenario setup, std::size_t samples) {
    using namespace composite_fixture;
    WorldState world;
    RandomStreams rng{seed};
    Timeline time;
    auto config = profile();
    config.bootstrap_dependencies = nullptr;
    config.dependency_projection = DependencyProjection{1, {{item, policy}, {item, peer}}, indexed};
    Context context{enrolled, setup.disabled ? 0 : enrolled};
    emit(0, "baseline", {}, {}, context);
    const auto initialize = measure([&] {
        require(enable_typed(world, rng, time, config, {}, enrolled), "typed fixture");
        require(enable_temporal(world, rng, time, &config), "temporal migration");
    });
    emit(0, "initialize", initialize, {}, context);
    const auto enrollment = measure([&] {
        for (std::size_t i = 0; i < enrolled; ++i)
            require(time.enroll_temporal(world, row(i, setup), allow_enrollment) == TimelineStatus::completed, "enrollment");
    });
    context.subscriptions = time.temporal_subscription_count();
    emit(0, "enroll", enrollment, {.pending = time.pending_count()}, context);
    for (std::size_t i = 0; i < samples + warmup; ++i) {
        const auto measured = i >= warmup;
        const auto through = time.now() + setup.ticks;
        Work total;
        if (setup.restore) {
            const auto before = time.advance(world, rng, through, AgendaWorkBudget{32, 32, 32}, allow);
            require(before.processed == 32 && before.more, "restore prefix");
            total.units += before.processed;
            total.events += before.events;
            CampaignArchiveBytes bytes;
            const auto capture = measure([&] { bytes = save(world, rng, time); });
            require(bytes.status == CampaignArchiveStatus::success, "mid-tie capture");
            context.archive = bytes.bytes.size();
            if (measured) emit(i - warmup, "save", capture, {.pending = time.pending_count()}, context);
            const auto restore = measure([&] {
                require(CampaignPersistence::load_typed(bytes.bytes, world, rng, time, config) ==
                        CampaignArchiveStatus::success, "mid-tie restore");
            });
            if (measured) emit(i - warmup, "restore", restore, {.pending = time.pending_count()}, context);
        }
        bool more{};
        std::size_t lot{};
        do {
            TimelineResult result;
            const auto elapsed = measure([&] {
                result = time.advance(world, rng, through, AgendaWorkBudget{batch, batch, batch}, allow);
            });
            require(result.status == TimelineStatus::completed || result.status == TimelineStatus::action_limit,
                    "advance");
            Work work{result.processed, result.events, result.events, 0, time.pending_count(),
                      result.more, lot == 0 ? setup.ticks : 0};
            if (measured) emit(i - warmup, lot++ == 0 ? "advance" : "drain", elapsed, work, context, false);
            total.units += result.processed;
            total.events += result.events;
            more = result.more;
        } while (more);
        require(total.events == setup.active && time.now() == through, "integrated crossing count");
        if (setup.invalidate || setup.active) {
            const auto rate = i % 2 == 0 ? -1 : 1;
            const auto order = temporal_change(time.last_agenda_id() + 1, through, actor, {},
                                                31, rate, 0, batch);
            const auto admission = measure([&] {
                require(time.schedule(world, order) == TimelineStatus::completed, "invalidation admission");
            });
            if (measured) emit(i - warmup, "schedule", admission, {.pending = time.pending_count()}, context, false);
            TimelineResult result;
            const auto invalidation = measure([&] {
                result = time.advance(world, rng, through, AgendaWorkBudget{batch, batch, batch}, allow);
            });
            require(result.status == TimelineStatus::completed && result.processed == 1, "invalidation");
            const auto affected = std::max(setup.dirty, setup.active);
            require(time.find(order.key.id)->receipt.state == (affected ? TimedState::accepted : TimedState::no_change),
                    "invalidation receipt");
            if (measured) emit(i - warmup, "invalidate", invalidation,
                {result.processed, result.events, affected, affected, time.pending_count(), result.more, 0},
                context, false);
        }
    }
    const auto snapshot = time.snapshot();
    Digest digest;
    for (const auto& record : snapshot.terminal)
        if (const auto* crossing = std::get_if<AgendaTemporalCrossing>(&record.request.payload))
            digest.crossing(record.request.key.due, crossing->slot, crossing->threshold, crossing->value,
                            crossing->rising);
    for (const auto& anchor : snapshot.anchors) {
        const auto value = time.temporal_value(anchor.definition.identity, time.now());
        require(value.has_value(), "confirmed projection");
        digest.add(static_cast<std::uint64_t>(*value));
    }
    digest.emit();
    const auto affected = std::max(setup.dirty, setup.active);
    for (std::size_t i = 0; i < snapshot.anchors.size(); ++i)
        require(snapshot.anchors[i].generation == (i < affected ? 1 + samples + warmup : 1), "selective generations");
    CampaignArchiveBytes final;
    const auto capture = measure([&] { final = save(world, rng, time); });
    require(final.status == CampaignArchiveStatus::success, "final capture");
    context.archive = final.bytes.size();
    emit(0, "archive", capture, {.pending = time.pending_count()}, context);
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 5) throw std::runtime_error("population profile scenario samples");
        const auto population = std::stoul(argv[1]);
        const std::string_view profile{argv[2]};
        auto setup = scenario(argv[3], population);
        setup.active = std::min<std::size_t>(population, setup.active);
        const auto samples = std::stoul(argv[4]);
        require(samples >= 32 && population >= 1000, "sample/population limits");
        std::cout << "sample,phase,ns,thread_cpu_ns,allocations,requested_bytes,rss_kib,units,events,evaluated,"
                     "invalidated,pending,pauses,ticks,population,enabled,subscriptions,archive_bytes\n";
        if (profile == "discrete") reference(population, setup, samples);
        else integrated(population, profile == "indexed", setup, samples);
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
