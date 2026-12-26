#include "fixtures/bonds.hpp"
#include "initiative_agenda.hpp"
#include "persistence_internal.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <source_location>

namespace {
using namespace bond_fixture;
using Path = std::filesystem::path;
Bytes read(const Path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error(path.string());
    return Bytes(std::istreambuf_iterator<char>{in}, {});
}
void check(bool good, std::source_location where = std::source_location::current()) {
    if (!good)
        std::cerr << "failed line " << where.line() << "\n";
    if (!good)
        throw std::runtime_error("engine differs from controlled H1 vector");
}
auto source(std::string name) {
    const auto kind = name.substr(0, name.find('-'));
    if (kind == "unlinked")
        return "unlinked";
    if (kind == "registered")
        return "free";
    if (kind == "historical" || kind == "admin")
        return "registered";
    if (kind == "voluntary" || kind == "legacy" || kind == "other")
        return "live";
    return "pending";
}
namespace i6 = corerpg::detail::i6;
void patch(Bytes& bytes, std::size_t offset, U value, unsigned width = 8) {
    for (unsigned i = 0; i < width; ++i)
        bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (i * 8));
}
void crc(Bytes& bytes) {
    patch(bytes, bytes.size() - 4,
          corerpg::detail::save_checksum(std::span{bytes}.first(bytes.size() - 4)), 4);
}
void exercise(const Path& dir) {
    Fixture f;
    Campaign c;
    check(f.activate(c, read(dir / "half")) != ok);
    f.authority->enabled = false;
    check(f.activate(c, read(dir / "live")) != ok);
    f.authority->enabled = true;
    check(f.activate(c, read(dir / "queued")) == ok);
    until(c, 5);
    check(c.organization_result(buyer, 6) == TimedState::rejected && !c.registration(learner, 6));
    check(f.restore(c, c.serialize_once()) == ok);
    for (U limit : {1345, 1346, 1347}) {
        auto image = read(dir / "pending");
        patch(image, 96, limit);
        crc(image);
        Campaign candidate;
        auto code = f.activate(candidate, image);
        if (limit == 1345) {
            std::cerr << "minus one " << int(code) << "\n";
            check(code == CampaignArchiveStatus::limit_exceeded);
            continue;
        }
        check(code == ok && candidate.usage().agenda_charge == 1346);
        until(candidate, 6);
        check(issue(candidate, 1, Act{Op::consent, market, {}, {}, 4, 0, 2}).status == completed);
        check(issue(candidate, 1, Bond{Verb::end, 1, ab}).status == completed);
        check(candidate.usage().agenda_charge == 1346);
        check(f.restore(candidate, candidate.serialize_once()) == ok);
    }
    Campaign holder;
    check(f.activate(holder, read(dir / "pending")) == ok);
    auto frame = read(dir / "frames" / "multi-1");
    check(f.restore(holder, frame) == ok);
    const auto valid = holder.serialize_once();
    for (std::size_t i = 0; i < frame.size(); ++i)
        check(Engine::restore_bonds(holder, std::span{frame}.first(i), f.settings(), f.seal) != ok);
    for (auto [off, val] : std::array<std::pair<U, U>, 8>{{{8, 20},
                                                           {frame.size() - 120 + 33, 2},
                                                           {frame.size() - 120 + 40, 42},
                                                           {frame.size() - 120 + 48, 901},
                                                           {frame.size() - 120 + 64, 2},
                                                           {frame.size() - 120 + 72, 4},
                                                           {frame.size() - 120 + 92, 37},
                                                           {frame.size() - 120 - 149 + 64, 17}}}) {
        auto bad = frame;
        patch(bad, off, val, off == 8 || off == frame.size() - 120 + 33 ? 1 : 8);
        crc(bad);
        check(f.restore(holder, bad) != ok);
    }
    f.authority->enabled = false;
    check(f.restore(holder, frame) != ok);
    f.authority->enabled = true;
    check(holder.serialize_once() == valid);
    std::cerr << "PASS half, offline, queued, 1346 +/-1, truncations " << frame.size()
              << ", CRC-valid mutations 8\n";
}
void verify(const Path& dir) {
    std::cout << "frame,bytes,id,tick,rev,R,debit,typed,origins,root,work\n";
    unsigned n{};
    for (const auto& entry : std::filesystem::directory_iterator(dir / "frames")) {
        const auto name = entry.path().filename().string();
        Fixture f;
        Campaign c;
        auto input = read(dir / source(name));
        auto status = f.activate(c, input);
        std::cerr << name << " activation " << unsigned(status);
        Campaign writer;
        check(f.restore(writer, c.serialize_once()) == ok);
        check(status == ok);
        const auto image = read(entry.path());
        status = f.restore(c, image);
        std::cerr << " restore " << unsigned(status) << "\n";
        check(status == ok && c.capture().serialize() == image && c.serialize_once() == image);
        U work{};
        for (auto id = writer.last_agenda_id() + 1; id <= c.last_agenda_id(); ++id) {
            const auto& expected = *Engine::inspect(c).timeline.find(id);
            const auto& r = expected.request;
            until(writer, r.key.due);
            const auto before = writer.serialize_once();
            const auto held = writer.capture();
            const auto run = [&]() {
                if (auto* a = i6::get<Bond>(&expected))
                    return issue(writer, r.actor.value(), *a, id);
                if (auto* v = i6::get<b::Fact>(&expected))
                    return issue(writer, r.actor.value(), *v, id);
                return issue(writer, r.actor.value(),
                             std::get<organization::Payload>(r.payload).act(), id,
                             r.causes.empty() ? 0 : r.causes.front().id);
            };
            // Independently drive a second writer through single-unit
            // reservations. Only the complete transaction may escape.
            Campaign sliced;
            if (const auto* fact = i6::get<b::Fact>(&expected)) {
                check(f.restore(sliced, before) == ok);
                b::Preparation progress;
                AgendaWorkBudget total{0, 0, 0, 0};
                for (unsigned n = 0;; ++n) {
                    check(n < 1024);
                    const auto step =
                        Engine::commit(sliced, r.key, r.actor, *fact, {1, 1, 1, 0}, &progress);
                    check(step.charged.actions == unsigned(n == 0) && step.charged.effects <= 1 &&
                          step.charged.events <= 1 && !step.charged.decisions);
                    total.actions += step.charged.actions;
                    total.effects += step.charged.effects;
                    total.events += step.charged.events;
                    if (step.status == completed) {
                        check(step.receipt == expected.receipt &&
                              total.effects == expected.receipt.revision_after -
                                                   expected.receipt.revision_before);
                        std::cerr << name << " sliced " << total.actions << ' ' << total.effects
                                  << ' ' << total.events << " 0\n";
                        break;
                    }
                    check((step.status == TimelineStatus::event_limit ||
                           step.status == TimelineStatus::effect_limit) &&
                          sliced.serialize_once() == before);
                }
            }
            const auto result = run();
            work = result.charged.actions + result.charged.events + result.charged.effects +
                   result.charged.decisions;
            check(result.status == completed && result.id == id &&
                  result.receipt == expected.receipt);
            check(held.serialize() == before);
            const auto after = writer.serialize_once();
            if (i6::get<b::Fact>(&expected))
                check(sliced.serialize_once() == after);
            check(f.restore(writer, after) == ok);
            const auto retry = run();
            check(retry.status == TimelineStatus::no_change && retry.receipt == expected.receipt &&
                  writer.serialize_once() == after);
        }
        check(writer.serialize_once() == image);
        const auto& l = Engine::inspect(writer).ledger;
        const auto u = c.usage();
        std::cout << name << "," << image.size() << "," << c.last_agenda_id() << "," << c.now()
                  << "," << c.revision() << "," << l.bytes << "," << u.agenda_charge << ","
                  << u.typed_core + 8 + u.block + u.reserved << "," << u.origins << ","
                  << u.root_charge << "," << work << "\n";
        ++n;
    }
    check(n == 33);
}
} // namespace
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    verify(argv[1]);
    exercise(argv[1]);
}
