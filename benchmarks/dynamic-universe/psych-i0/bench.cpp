#include "compact.hpp"
#include "metrics.hpp"
#include <corerpg/typed_state.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <fcntl.h>
#include <unistd.h>

namespace lab {
namespace {
using namespace std::string_view_literals;
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
constexpr Id seed = 3505;
Id mix(Id z) { // stateless SplitMix64 for inputs only
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}
Score sample(Id key) { return static_cast<Score>(int(mix(key) % 1601) - 800); }
Id peer(Id i, Id j, Id n) { return (i - 1 + j) % n + 1; }
Edge edge(Id i, Id j, Id n) {
    return {peer(i, j, n), j + 1, i * 512 + j, std::uint16_t(1 + j % 16), sample(i + j + seed)};
}
Episode episode(Id i, Id j, Id n) {
    return {peer(i, j, n), j + 1, i * 512 + j, std::uint16_t(1 + j % 16),
            sample(i * 512 + j + seed), std::uint16_t(mix(i + j) % 1001)};
}
Input fixture(Id n, std::string_view scenario, unsigned edges, unsigned memories) {
    Input rows(n);
    for (Id i = 1; i <= n; ++i) {
        auto& row = rows[i - 1];
        auto e = edges, m = memories;
        if (scenario == "off") continue;
        if (scenario == "mixed") {
            const auto group = i % 20;
            if (group >= 12) continue;
            e = group == 0 ? 12 : group == 1 ? 4 : 0;
            m = group == 0 ? 32 : group == 1 ? 8 : 0;
        }
        if (scenario == "limitA") m = i <= 7023 ? 2 : 1;
        row.enabled = true;
        for (Id j = 0; j < 16; ++j) row.fields[j] = sample(seed + i * 32 + j);
        for (Id j = 0; j < 8; ++j)
            row.interests.push_back({std::uint16_t(j * 32 + 1 + mix(seed + i + j) % 32),
                                     sample(seed + i * 32 + 16 + j)});
        for (Id j = 1; j <= e; ++j) row.edges.push_back(edge(i, j, n));
        std::ranges::sort(row.edges, {}, &Edge::target);
        for (Id j = 1; j <= m; ++j) row.episodes.push_back(episode(i, j, n));
    }
    return rows;
}
struct Facts {
    Id profiles{}, edges{}, episodes{}, properties{}, items{}, payload{};
    explicit Facts(const Input& rows) {
        for (auto& r : rows) {
            if (!r.enabled) continue;
            ++profiles;
            const auto e = r.edges.size(), m = r.episodes.size();
            edges += e;
            episodes += m;
            properties += 18 + 5 * bool(e) + 6 * bool(m);
            items += 16 + e * 5 + m * 6;
            payload += 474 + 65 * bool(e) + 45 * e + 78 * bool(m) + 54 * m;
        }
    }
    Id bytes() const { return envelope + profiles * owner_bytes + edge_bytes * edges + episode_bytes * episodes; }
};
Id verify(const Store& s, const Input& rows) {
    Id h = 14695981039346656037ULL;
    auto word = [&](Id x) { h = (h ^ x) * 1099511628211ULL; };
    for (Id i = 1; i <= rows.size(); ++i) {
        const auto row = s.read(i);
        check(row == rows[i - 1], "semantic mismatch");
        word(i);
        word(row.enabled);
        for (auto x : row.fields) word(x);
        for (auto x : row.interests) { word(x.key); word(x.weight); }
        word(row.edges.size());
        for (auto x : row.edges) {
            word(x.target); word(x.tick); word(x.cause); word(x.context); word(x.trust);
        }
        word(row.episodes.size());
        for (auto x : row.episodes) {
            word(x.source); word(x.tick); word(x.cause); word(x.kind); word(x.appraisal); word(x.confidence);
        }
    }
    return h;
}

void durable(const std::string& path, const Bytes& bytes) {
    const int fd = open(path.c_str(), O_CREAT | O_WRONLY | O_TRUNC | O_NOFOLLOW, 0600);
    check(fd >= 0, "open");
    for (std::size_t offset = 0; offset < bytes.size();) {
        auto done = write(fd, bytes.data() + offset, bytes.size() - offset);
        check(done > 0, "write");
        offset += done;
    }
    check(fsync(fd) == 0 && close(fd) == 0, "flush");
}
Bytes read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto len = file.tellg();
    check(len > 0 && len <= 64 * 1024 * 1024, "file size");
    Bytes out(static_cast<std::size_t>(len));
    check(bool(file.seekg(0).read(reinterpret_cast<char*>(out.data()), len)), "read");
    return out;
}

void io(Store& s, const Input& input, const std::string& path, int repeats) {
    const auto before = verify(s, input);
    std::size_t bytes{};
    for (int i = -1; i < repeats; ++i) {
        measure("save_fsync", i, 1, [&] {
            auto out = s.save();
            bytes = out.size();
            durable(path, out);
        });
        measure("read_restore", i, 1, [&] { check(s.load(read_file(path)), "restore"); });
        check(read_file(path) == s.save(), "non-canonical roundtrip");
    }
    check(before == verify(s, input), "restore mismatch");
    std::cerr << "archive " << bytes << " digest " << before << '\n';
}

// Input, participant selection and assertions over full rows live outside the clock.
void active(Store& s, const Input& input, std::string_view backend, int samples) {
    std::vector<Id> enabled;
    for (Id i = 1; i <= input.size(); ++i) if (input[i - 1].enabled) enabled.push_back(i);
    const auto total = enabled.size();
    check(total >= 64, "not enough owners");
    auto* b = dynamic_cast<Compact*>(&s);
    const auto before = verify(s, input);
    Id sink{};
    for (auto phase : {"local_1pct"sv, "scatter_10pct"sv, "scatter64"sv}) {
        const auto count = phase == "scatter64" ? 64 : total / (phase == "local_1pct" ? 100 : 10);
        if (phase == "scatter_10pct") std::ranges::sort(enabled, {}, [](Id id) { return mix(seed + id); });
        if (backend == "scan" && phase != "scatter64") continue;
        std::vector<Id> ids(count);
        for (int i = -8; i < samples; ++i) {
            const std::size_t pos = ((i + 8) / 2 * count) % total;
            for (std::size_t j = 0; j < count; ++j) ids[j] = enabled[(pos + j) % total];
            if (phase == "scatter64") {
                measure("read64", i, count, [&] {
                    for (auto id : ids) sink += static_cast<std::uint16_t>(s.peek(id));
                });
                measure("read_rows64", i, count, [&] {
                    for (auto id : ids) {
                        auto r = s.read(id);
                        sink += r.edges.size() + r.episodes.size() + r.interests[0].key;
                    }
                });
                if (b) {
                    Compact::Stage stage;
                    measure("stage64", i, count, [&] { check(b->stage(stage, ids, i % 2 ? -1 : 1), "stage"); });
                    sink += stage[63].index;
                }
            }
            measure(phase, i, count, [&] {
                auto pending = std::span<const Id>{ids};
                while (!pending.empty()) {
                    const auto n = std::min(pending.size(), std::size_t{64});
                    check(s.adjust(pending.first(n), i % 2 ? -1 : 1), "adjust");
                    pending = pending.subspan(n);
                }
            });
        }
    }
    if (b) {
        for (int i = -2; i < 32; ++i) {
            measure("validate_all", i, total, [&] { check(b->validate(), "validate"); });
            measure("reindex", i, total, [&] { b->rebuild(); });
        }
    }
    check(before == verify(s, input), "activity drift");
    std::cerr << "sink " << sink << '\n';
}

void edits(Store& s, const Input& input, bool retained, int samples) {
    const Id n = input.size();
    const auto& row = input.front();
    auto e = row.edges;
    e.push_back(edge(1, e.size() + 1, n));
    auto m = row.episodes;
    m.push_back(episode(1, m.size() + 1, n));
    check(e.size() <= 64 && m.size() <= 64, "scope");
    const auto before = verify(s, input);
    std::array<Id,64> ids;
    std::iota(ids.begin(), ids.end(), Id{1});
    for (int i = -2; i < samples; ++i) {
        measure("adjust_one", i, 1, [&] {
            check(s.adjust(std::span{ids}.first(1), 1), "adjust one");
        });
        check(s.adjust(std::span{ids}.first(1), -1), "undo");
        measure("add_edge", i, 1, [&] { check(s.replace_edges(1, e), "add edge"); });
        check(s.read(1).edges == e, "inserted edge lost");
        measure("remove_edge", i, 1, [&] { check(s.replace_edges(1, row.edges), "remove edge"); });
        measure("add_episode", i, 1, [&] { check(s.replace_episodes(1, m), "add episode"); });
        check(s.read(1).episodes == m, "inserted episode lost");
        measure("remove_episode", i, 1, [&] { check(s.replace_episodes(1, row.episodes), "remove episode"); });
        if (retained) {
            s.retain(true);
            measure("retained64", i, 64, [&] { check(s.adjust(ids, i % 2 ? -1 : 1), "detach"); });
            s.retain(false);
        }
    }
    check(before == verify(s, input), "edit drift");
}

void growth(Compact& b, Input& input) {
    // All owners start at 4/8, first reach 12/32, then attempt 30/100.
    // The pair is two publications, not an atomic two-effect transaction.
    const auto n = input.size();
    int wave = 0;
    for (auto [e, m] : {std::pair{12u,32u}, std::pair{30u,100u}}) {
        for (Id first = 1; first <= n; first += 100) {
            auto last = std::min(first + 100, n + 1);
            bool full = false;
            std::vector<Row> next;
            for (auto i = first; i < last; ++i) {
                auto& row = next.emplace_back(input[i - 1]);
                for (Id j = row.edges.size() + 1; j <= e; ++j) row.edges.push_back(edge(i, j, n));
                std::ranges::sort(row.edges, {}, &Edge::target);
                for (Id j = row.episodes.size() + 1; j <= m; ++j) row.episodes.push_back(episode(i, j, n));
            }
            Id rejected{};
            measure(e == 12 ? "grow_12_32" : "grow_30_100", wave++, last - first, [&] {
                for (Id i = first; i < last; ++i) {
                    auto& r = input[i - 1];
                    auto& target = next[i - first];
                    if (!b.replace_edges(i, target.edges)) {
                        rejected = edge_bytes * (e - r.edges.size());
                        full = true;
                        break;
                    }
                    r.edges.swap(target.edges);
                    if (!b.replace_episodes(i, target.episodes)) {
                        rejected = episode_bytes * (m - r.episodes.size());
                        full = true;
                        break;
                    }
                    r.episodes.swap(target.episodes);
                }
            });
            if (full) {
                auto f = Facts(input);
                check(f.bytes() == b.size() && b.size() + rejected > domain_cap, "false rejection");
                const auto before = b.save();
                auto row = input.back();
                for (Id j = row.episodes.size() + 1; j <= m; ++j) row.episodes.push_back(episode(n, j, n));
                check(!b.replace_episodes(n, row.episodes) && before == b.save(), "overdraft");
                verify(b, input);
                std::cerr << "full " << f.edges << ' ' << f.episodes << ' ' << b.size() << ' ' << rejected << '\n';
                auto& last_row = input.back();
                while (domain_cap - b.size() >= episode_bytes) {
                    last_row.episodes.push_back(episode(n, last_row.episodes.size() + 1, n));
                    check(b.replace_episodes(n, last_row.episodes), "last episode");
                }
                const auto exact = b.save();
                auto excess = last_row.episodes;
                excess.push_back(episode(n, excess.size() + 1, n));
                check(!b.replace_episodes(n, excess) && b.save() == exact, "single episode overdraft");
                std::cerr << "lastB " << b.size() << " remaining " << domain_cap - b.size() << '\n';
                return;
            }
        }
        check(Facts(input).bytes() == b.size(), "growth drift");
        std::cerr << "wave " << e << ' ' << m << ' ' << b.size() << '\n';
    }
    check(n == 1000, "missing exhaustion");
}

void at_limit(Store& a, Input& input) {
    auto owner = input.size();
    auto& row = input.back();
    auto next = row.episodes;
    next.push_back(episode(owner, 2, owner));
    check(a.replace_episodes(owner, next), "last item");
    row.episodes = next;
    check(Facts(input).items == 262144, "did not reach A cap");
    const auto before = a.save();
    next.push_back(episode(owner, 3, owner));
    measure("reject_at_limit", 0, 1, [&] { check(!a.replace_episodes(owner, next), "overdraft A"); });
    check(before == a.save(), "partial A");
    verify(a, input);
    std::cerr << "fullA 262144 262150\n";
}

void negatives() {
    auto input = fixture(128, "simple", 4, 8);
    Compact b(128);
    check(b.activate(input), "negative setup");
    const auto before = b.save();
    std::array<Id,65> ids;
    std::iota(ids.begin(), ids.end(), Id{1});
    for (bool is_b : {true, false}) {
        auto s = is_b ? compact(128) : typed(128);
        check(s->activate(input), "limit setup");
        const auto initial = s->save();
        check(!s->adjust(ids, 1) && initial == s->save(), "effect cap");
        check(s->adjust(std::span{ids}.first(64), 1), "effect cap 64");
    }
    auto many = fixture(128, "simple", 0, 65);
    auto a = typed(128);
    check(a->activate(input), "read setup");
    const auto unchanged = a->save();
    check(!a->replace_episodes(1, many[0].episodes) && unchanged == a->save(), "read cap");
    many[0].episodes.pop_back();
    check(a->replace_episodes(1, many[0].episodes), "read cap 64");
#ifndef LAB_SANITIZED
    bool failed = false;
    fail_after(0);
    try { b.replace_episodes(1, input[0].episodes); }
    catch (std::bad_alloc&) { failed = true; }
    fail_after(-1);
    check(failed && before == b.save(), "bad_alloc in replace");
    // Make the live state different, so a premature swap cannot go undetected.
    check(b.adjust(std::span{ids}.first(1), 1), "change");
    const auto changed = b.save();
    int cuts = 0;
    for (; cuts < 1024; ++cuts) {
        fail_after(cuts);
        bool ok = b.load(before);
        fail_after(-1);
        if (ok) break;
        check(changed == b.save(), "bad_alloc in load");
    }
    check(cuts > 0 && cuts < 1024 && before == b.save(), "restore failure sweep");
    std::cout << "B restore allocation cuts=" << cuts << " and first replace allocation\n";
#endif
    std::cout << "64/65 effects A+B and distinct read dependencies A checked\n";
}

void run(std::string_view backend, Id n, std::string_view name, unsigned e, unsigned m,
         const std::string& path, bool restore_only) {
    const bool is_b = backend == "B";
    check(n == 1000 || n == 10000 || n == 30000, "scale");
    check((is_b || backend == "A" || backend == "scan") && e <= 30 && m <= 100, "scenario");
    std::puts("phase,sample,units,ns,cpu_ns,calls,requested,live_before,live_after,peak_live,hwm_kib,arena,free,rss_kib");
    measure("baseline", 0, 0, [] {});
    Input input;
    measure("fixture", 0, n, [&] { input = fixture(n, name, e, m); });
    const auto f = Facts(input);
    std::cerr << "input " << f.profiles << ' ' << f.edges << ' ' << f.episodes << ' '
              << f.properties << ' ' << f.items << ' ' << f.payload << ' ' << f.bytes() << '\n';
    std::unique_ptr<Store> store;
    measure("setup", 0, n, [&] { store = is_b ? compact(n) : typed(n, backend != "scan"); });
    if (restore_only) {
        auto image = read_file(path);
        check(store->load(image) && store->save() == image, "cross-process restore");
        if (name == "age") {
            for (Id i = 1; i <= n; ++i) input[i - 1] = store->read(i);
        }
        std::cerr << "cross " << verify(*store, input) << '\n';
        return;
    }
    auto* b = dynamic_cast<Compact*>(store.get());
    bool ok{};
    measure("activate", 0, n, [&] { ok = store->activate(input); });
    const bool fits = b ? f.bytes() <= domain_cap : f.items <= 262144 && f.properties <= 262144;
    check(ok == fits, "unexpected capacity");
    if (!ok) {
        // A failed activation must leave the same store eligible for a new profile.
        Input off(n);
        check(store->activate(off), "cannot retry");
        verify(*store, off);
        std::cerr << "rejected clean\n";
        return;
    }
    if (b) check(b->size() == f.bytes(), "width drift");
    std::cerr << "accepted " << verify(*store, input) << '\n';
    if (name == "idle") {
        // Zero work: pure capture with no requested mutations.
        const auto initial = store->save();
        check(store->save() == initial, "idle drift");
        return io(*store, input, path, 4);
    }
    if (name == "limitA") return at_limit(*store, input);
    if (name == "age") {
        check(b != nullptr, "growth backend");
        growth(*b, input);
    } else if (f.profiles) {
        active(*store, input, backend, 512);
        if (name == "base" || name == "medium" || name == "rich")
            edits(*store, input, !b, 32);
    }
    io(*store, input, path, n == 10000 && (name == "base" || name == "rich") ? 32 : 4);
}
}
}

int main(int argc, char** argv) try {
    if (argc == 1) {
        using namespace lab;
        oracle();
        negatives();
        std::cout << "size/align Hot=" << sizeof(Hot) << '/' << alignof(Hot)
                  << " Cold=" << sizeof(Cold) << '/' << alignof(Cold)
                  << " Interest=" << sizeof(Interest) << '/' << alignof(Interest)
                  << " Edge=" << sizeof(Edge) << '/' << alignof(Edge)
                  << " Episode=" << sizeof(Episode) << '/' << alignof(Episode)
                  << " Stage=" << sizeof(Compact::Stage)
                  << " ScalarValue=" << sizeof(corerpg::typed::ScalarValue)
                  << " InitialProperty=" << sizeof(corerpg::typed::InitialProperty) << '\n';
        return 0;
    }
    if (argc != 7 && argc != 8) return 2;
    lab::run(argv[1], std::stoull(argv[2]), argv[3], std::stoul(argv[4]), std::stoul(argv[5]),
             argv[6], argc == 8);
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAILED " << e.what() << '\n';
    return 1;
}
