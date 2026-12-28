// Test driver linked to the unchanged TIME18 Core. No TIME19 reader here.
#include "fixtures/adaptation.hpp"
#include "persistence_internal.hpp"
#include <corerpg/history.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>

namespace {
using namespace adaptation_fixture;
using Path = std::filesystem::path;
void check(bool good) {
    if (!good) throw std::runtime_error("Core preflight invariant");
}
Bytes read(const Path& file) {
    std::ifstream in(file, std::ios::binary);
    check(in.good());
    return Bytes(std::istreambuf_iterator<char>{in}, {});
}
void write(const Path& file, const Campaign& c) {
    const auto image = c.serialize_once();
    check(!image.empty() && image == c.capture().serialize());
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(image.data()), image.size());
    check(out.good());
    std::cout << file.filename().string() << " " << image.size() << " " << c.revision()
              << " " << c.last_agenda_id() << " ";
    for (auto v : HistoryPersistence::hash(image))
        std::cout << std::hex << std::setfill('0') << std::setw(2) << unsigned(v);
    std::cout << std::dec << "\n";
}
auto restore(Campaign& c, const Bytes& image) {
    return c.restore_adaptation(image, inventory_profile(), project_policy(), two_sessions(),
                                branch, pack, 0, config().limits);
}
void pair(Campaign& c, typed::StructuralChange op, unsigned count = 2, EntityId a = helper, EntityId b = learner) {
    const std::array<typed::EntityTarget, 2> people{a, b};
    const std::array<typed::CompositeEffect, 2> changes{
        typed::ChangeRelation{a, RelationKind{51}, b, op},
        typed::ChangeRelation{b, RelationKind{51}, a, op}};
    const auto rev = c.revision();
    check(c.apply({1, personal_fixture::campaign, 100 + rev, 12, b, 7,
        15, rev, 8, people, {}, std::span{changes}.first(count)}).status == typed::StateStatus::ok);
    check(c.revision() == rev + count);
}
void seed(const Path& path) {
    const auto p = project_policy();
    Campaign base, old, c;
    Migration report{};
    check(seed_inventory(base, p));
    check(old.enable_initiative(base.serialize_once(), inventory_profile(), p,
        two_sessions(), branch, report, config().limits) == ok);
    write(path/"legacy17", old);
    const auto bytes = old.serialize_once();
    check(old.restore_initiative(bytes, inventory_profile(), p, two_sessions(), branch, config().limits) == ok);
    check(old.serialize_once() == bytes);
    check(c.enable_adaptation(bytes, inventory_profile(), p, two_sessions(), branch,
        pack, report, config().limits) == ok && report.activation_id == 0);
    std::cout << "actors " << learner.value() << " " << helper.value() << " "
              << buyer.value() << " " << stranger.value() << " " << workshop_unit.value() << "\n";
    auto save = [&](const char* name) {
        const auto image = c.serialize_once();
        Campaign copy;
        check(restore(copy, image) == ok && copy.serialize_once() == image);
        write(path/name, copy);
    };
    save("empty");
    auto act = [&](U tick, EntityId actor, const Act& a) {
        const auto id = queue(c, tick, actor, a);
        until(c, tick);
        check(c.organization_result(actor, id) == on);
        return id;
    };
    for (auto actor : {learner, helper, stranger})
        act(1, buyer, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
    save("free");
    using enum typed::StructuralChange;
    pair(c, add, 1);
    save("half");
    check(restore(c, read(path/"free")) == ok);
    pair(c, add);
    save("live");
    pair(c, add, 2, stranger, buyer);
    save("double");
    check(restore(c, read(path/"live")) == ok);
    const auto claim = act(2, learner, {Op::declare_relationship, workshop_unit, helper, {}, 0, 0, 1});
    save("declared");
    act(3, helper, {Op::consent, workshop_unit, {}, {}, claim, 0, 1});
    save("pending");
    for (U limit : {913u, 914u, 915u}) {
        // A smaller caller configuration. It must still be a valid TIME18 image.
        auto image = c.serialize_once();
        for (unsigned i = 0; i != 8; ++i) image[96+i] = (limit >> (8*i)) & 255;
        const auto checksum = corerpg::detail::save_checksum(std::span{image}.first(image.size()-4));
        for (unsigned i = 0; i != 4; ++i) image[image.size()-4+i] = (checksum >> (8*i)) & 255;
        Campaign limited;
        check(restore(limited, image) == ok && limited.serialize_once() == image);
        write(path/std::to_string(limit), limited);
    }
    queue(c, 5, buyer, {Op::register_relationship, workshop_unit, {}, {}, claim});
    save("queued");
    until(c, 5);
    check(c.registration(learner, c.last_agenda_id()).has_value());
    save("registered");
    pair(c, remove);
    save("unlinked");
}
U word(const Bytes& b, size_t i, unsigned n = 8) {
    U v{};
    while (n) v = (v << 8) | b.at(i + --n);
    return v;
}
void old_reader(const Path& dir) {
    Campaign c;
    const auto before = read(dir/"pending");
    check(restore(c, before) == ok);
    size_t count{};
    for (const auto& entry : std::filesystem::directory_iterator(dir/"frames")) {
        const auto bytes = read(entry.path());
        const auto data = std::span{bytes};
        check(word(bytes, 8, 4) == 19 && word(bytes, 232, 4) == 12);
        const auto n = word(bytes, 24);
        check(n >= 116 && n <= data.size() - 228);
        check(corerpg::detail::save_checksum(data.subspan(224, n-4)) == word(bytes, 220+n, 4));
        check(corerpg::detail::save_checksum(data.first(data.size()-4)) == word(bytes, bytes.size()-4, 4));
        check(restore(c, bytes) == CampaignArchiveStatus::unsupported_version);
        check(c.serialize_once() == before);
        ++count;
    }
    check(count > 0);
    std::cout << "Core CRC32C x2, old reader unsupported_version, unchanged writer PASS " << count << "\n";
}
} // namespace
int main(int argc, char** argv) {
    if (argc != 3) return 1;
    if (std::string_view(argv[1]) == "seed") seed(argv[2]);
    else if (std::string_view(argv[1]) == "old") old_reader(argv[2]);
    else return 1;
}
