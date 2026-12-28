    constexpr std::array<std::uint8_t,4> manifest{'P','4','2','S'};
    const auto authority = std::make_shared<StorageProbeAuthority>(n);
    auto seal=std::make_shared<bonds::Seal>();
    seal_fixture(*seal,false);
    seal->authority=authority;
    const auto cut=seal->migration.activation_id;
    const bonds::Config settings{profile,p,initiative_catalog,branch,manifest,cut,cfg.limits,&trusted};
    tracing=true;
    mark("fixture");
    const auto image=read_image(mode=="enable18"?"17.bin":mode=="enable19"?"18.bin":"19.bin");
    mark("input",image.size(),image.capacity());
    Snapshot held;
    if(mode=="enable18"){
        check(c.restore_initiative(image,profile,p,initiative_catalog,branch,cfg.limits,&trusted)==ok);
        mark("enable18");
        check(c.enable_adaptation(image,profile,p,initiative_catalog,branch,manifest,report,cfg.limits,&trusted)==ok);
    } else if(mode=="enable19"){
        check(c.restore_adaptation(image,profile,p,initiative_catalog,branch,manifest,cut,cfg.limits,&trusted)==ok);
        mark("enable19");
        std::shared_ptr<const bonds::Seal> result;
        check(BondRoot::activate(c,image,settings,seal->modes,authority,1,result)==ok);
    } else {
        if(mode!="fresh") check(BondRoot::restore_bonds(c,image,settings,seal)==ok);
        if(mode=="held") {mark("capture"); held=c.capture();}
        mark(mode.data());
        if(mode=="save"){
            const auto saved=c.serialize_once();
            mark("saved",saved.size(),saved.capacity());
            check(saved==image);
        } else check(BondRoot::restore_bonds(c,image,settings,seal)==ok);
    }
    mark("stable");
    tracing=false;
    check(c.now()==training_tick+6 && c.usage().pending==128);
    const auto canonical=c.serialize_once();
    check(canonical==read_image(mode=="enable18"?"18.bin":"19.bin"));
    if(mode=="held") check(held.serialize()==canonical);
    print_digest("verified",canonical);
    return 0;
