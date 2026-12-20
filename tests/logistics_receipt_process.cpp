#include "fixtures/logistics_fixture.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
using namespace logistics_fixture;

bool lifecycle(Campaign &world, typed::Lifecycle state) {
    const std::array<typed::EntityTarget, 2> participants{seller, carrier};
    const std::array<typed::CompositeEffect, 1> effects{typed::EditEntity{carrier, typed::TransitionLifecycle{state}}};
    return world.apply({1, inventory_profile().campaign, 1, seller.value(), seller,
                        7, 1, world.revision(), 1, participants, {}, effects}).status == typed::StateStatus::ok;
}

void crc32c(Bytes &image) {
    std::uint32_t crc = 0xffffffffu;
    for (auto byte : std::span{image}.first(image.size() - 4)) {
        crc ^= byte;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0x82f63b78u : 0u);
    }
    for (unsigned i = 0; i < 4; ++i)
        image.at(image.size() - 4 + i) = static_cast<std::uint8_t>(~crc >> (8 * i));
}

bool reserved(const Campaign &world, U shipment) {
    const auto source = world.stock(seller, origin);
    const auto sink = world.stock(buyer, destination);
    const auto progress = world.logistics_progress(carrier, shipment);
    return source && source->remaining == 10 && source->reserved == 6 && sink && !sink->remaining &&
        progress && progress->latest == shipment && progress->state == freight::State::reserved &&
        progress->custodian == carrier && progress->cargo == std::vector<U>{6};
}

int write(const std::filesystem::path &path) {
    Campaign world;
    if (!seed_inventory(world, rules())) return 1;
    auto reserve = operation(freight::Operation::reserve);
    reserve.scope = market;
    reserve.terms = 1;
    reserve.peer = carrier;
    reserve.expires = 20;
    reserve.lines = {{origin, destination, cargo, 6}};
    reserve.route = {{enterprise, support_unit, 5}};
    if (world.provision(1, 1, seller, reserve) != completed) return 2;
    until(world, 1);
    const auto load = operation(freight::Operation::load, 1, 1);
    const auto id = world.last_agenda_id() + 1;
    if (id != 3 || world.provision(id, 3, carrier, load) != completed || !reserved(world, 1) ||
        !lifecycle(world, typed::Lifecycle::inactive)) return 3;
    const auto revision = world.revision();
    until(world, 3);
    if (!reserved(world, 1) || world.revision() != revision) return 4;
    const auto terminal = world.logistics_receipt(carrier, id);
    if (!terminal || terminal->receipt.state != TimedState::rejected || terminal->act != load ||
        terminal->causes != std::vector<AgendaCause>{{1, CauseKind::association}}) return 5;
    const auto image = world.serialize_once();
    std::ofstream output{path, std::ios::binary | std::ios::trunc};
    output.write(reinterpret_cast<const char*>(image.data()), static_cast<std::streamsize>(image.size()));
    output.close();
    std::cout << "state=rejected typed_status=" << static_cast<int>(terminal->receipt.typed_status)
              << " rejection=" << static_cast<int>(terminal->receipt.rejection) << '\n';
    return output && terminal->receipt.typed_status == typed::StateStatus::ok &&
        terminal->receipt.rejection == ActionRejection::precondition_failed ? 0 : 6;
}

int read(const std::filesystem::path &path) {
    std::ifstream input{path, std::ios::binary};
    const Bytes image{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    Campaign world;
    const auto policy = rules();
    const auto restore = [&](const Bytes &bytes) {
        return world.restore(bytes, inventory_profile(), policy, branch, config().limits);
    };
    const auto status = restore(image);
    std::cout << "restore_status=" << static_cast<int>(status) << '\n';
    if (status != ok || !reserved(world, 1) || world.serialize_once() != image) return 7;
    const auto load = operation(freight::Operation::load, 1, 1);
    if (world.provision(3, 3, carrier, load) != no_change || world.serialize_once() != image) return 8;

    // The highest terminal ID owns the final 36-byte receipt before the outer CRC.
    auto adulterated = image;
    const auto last_receipt = adulterated.size() - 4 - 36;
    if (adulterated.at(last_receipt) != static_cast<std::uint8_t>(TimedState::rejected) ||
        adulterated.at(last_receipt + 2) != static_cast<std::uint8_t>(typed::StateStatus::ok)) return 9;
    adulterated.at(last_receipt + 2) = static_cast<std::uint8_t>(typed::StateStatus::domain_rejected);
    crc32c(adulterated);
    if (restore(adulterated) != CampaignArchiveStatus::invalid_timeline || world.serialize_once() != image) return 10;

    if (!lifecycle(world, typed::Lifecycle::active) || world.provision(4, 4, carrier, load) != completed) return 11;
    until(world, 9);
    const auto arrival = world.logistics_progress(carrier, 1);
    if (!arrival || arrival->state != freight::State::arrived || arrival->location != support_unit) return 12;
    auto receive = operation(freight::Operation::receive, 1, arrival->latest);
    receive.lines = {{cargo, destination, {}, 6}};
    const auto id = world.last_agenda_id() + 1;
    if (world.provision(id, 10, carrier, receive) != completed) return 13;
    until(world, 10);
    const auto source = world.stock(seller, origin);
    const auto destination_stock = world.stock(buyer, destination);
    const auto after = world.logistics_progress(carrier, 1);
    if (!source || source->remaining != 4 || source->reserved || !destination_stock ||
        destination_stock->remaining != 6 || !after || after->cargo != std::vector<U>{0} ||
        world.provision(id, 10, carrier, receive) != no_change) return 14;
    std::cout << "adulteration=rejected source=4 reserved=0 transit=0 destination=6 duplicate=no_change\n";
    return 0;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 15;
    const std::string_view mode{argv[1]};
    if (mode == "write") return write(argv[2]);
    if (mode == "read") return read(argv[2]);
    return 15;
}
