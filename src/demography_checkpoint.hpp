#pragma once
#include "demography_stage.hpp"

namespace corerpg::psych::detail::demography {
// Private P03.6 adapter. The provider owns the native/registry lineage pair,
// descriptor and immutable current pointer, independently of both byte streams.
// Neither keys nor authorization to publish a generation travel in the image.
struct SealBounds {
    // Includes outstanding H1 rights. These independent caller limits can
    // only tighten the catalog, Stage and policy limits.
    U save{}, agenda{}, extension{}, envelope{}, custody{}, origins{}, root{}, archive{}, object{};
};
// Independently provisioned initial checkpoint context. The provider pins one
// immutable profile per native lineage, checkpoint hash and authority digest.
// This is external trusted configuration, not metadata supplied by the DMP.
// Only the closed fixture implements it; no new wire field or cost is implied.
struct SealProfile {
    Vector cap;
    Budget budget;
    Usage core;
    U entry_bytes{}, reserved_streams{};
};
struct RestoreTrace {
    unsigned legacy_image{}, root{}, stage{}, result{};
    bool operator==(const RestoreTrace&) const = default;
};
struct CheckpointProvider {
    virtual ~CheckpointProvider() = default;
    virtual U registry_id(Lineage) const noexcept = 0;
    virtual SealBounds bounds() const noexcept = 0;
    virtual const SealProfile* initial_profile(Lineage, const Hash& checkpoint,
                                               const Hash& authority) const noexcept = 0;
    virtual Bytes descriptor() const = 0;
    virtual bool verify(View message, View signature) const = 0;
    virtual bool current(Lineage, View pointer) const = 0;
};
struct SealedImage {
    Bytes image, custody, catalog;
    bool operator==(const SealedImage&) const = default;
};
struct SealContext {
    const bonds::Config& config;
    std::shared_ptr<const ClosedAuthority> authority;
    std::shared_ptr<const bonds::Seal> certificate;
    std::shared_ptr<const ConsentRegistry> registry;
    Vector cap;
};
struct SealCodec {
    // Two-phase issue: obtain the exact preimage, then verify the provider's
    // response against a fresh projection. Neither call advances the pointer.
    static std::optional<Bytes> message(const Stage&, const CheckpointProvider&);
    static std::optional<SealedImage> finish(const Stage&, const CheckpointProvider&, View signature);
    // Detached result. Caller must retire old sessions on publication.
    static std::unique_ptr<Stage> restore(const SealedImage&, const SealContext&, const CheckpointProvider&, RestoreTrace* = nullptr);
private:
    struct Draft;
    static Draft project(const Stage&, const CheckpointProvider&);
};
}
