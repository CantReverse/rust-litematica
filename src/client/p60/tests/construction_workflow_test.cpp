#define RUST_CAPTURE_TEST
#define RUST_PREVIEW_APP
#include "validator.cpp"
#include <iostream>
int main() {
    using namespace construction_workflow;using namespace construction_controls;
    unsigned failures=0;auto check=[&](bool b){failures+=!b;};Coordinator c;
    std::vector<preview::Match> matches(2);
    auto choose=[&](Mode m,int b,int u,int p,bool cal,bool busy,bool failed,bool allowed,ULONGLONG tick){return c.choose(m,b,u,p,matches,cal,busy,failed,allowed,tick);};
    check(choose(Mode::Combined,0,-1,-1,false,false,false,true,1000).action==Action::None);
    check(choose(Mode::Combined,0,-1,-1,true,false,false,true,1000).action==Action::Build);
    check(choose(Mode::Combined,1,-1,-1,true,true,false,true,1000).action==Action::None);
    matches[0].state=preview::State::NeedsUpgrade;c.completions(Mode::Combined,{1,0,1000},{},200);
    check(choose(Mode::Combined,1,0,0,true,false,false,true,1199).action==Action::None);
    check(choose(Mode::Combined,1,0,0,true,false,false,true,1200).action==Action::Upgrade);
    check(choose(Mode::Combined,1,1,-1,true,false,false,true,1200).target==1);
    check(choose(Mode::Combined,1,1,-1,true,false,false,true,1200).action==Action::Upgrade);
    check(choose(Mode::Combined,1,-1,-1,true,false,false,true,1200).action==Action::Build);
    check(choose(Mode::Combined,-1,-1,-1,true,false,false,true,1200).target==-1);
    check(choose(Mode::Combined,1,0,0,true,false,false,true,1200).target==0);
    check(choose(Mode::Combined,1,0,0,true,false,true,true,1200).action==Action::None);
    check(choose(Mode::Combined,1,0,0,true,false,false,false,1200).action==Action::None);
    check(c.preferred==0); // stale world/menu pause retains the unfinished piece.
    matches[0].state=preview::State::Complete;c.completions(Mode::Combined,{1,0,1000},{1,0,1300},200,200);
    check(choose(Mode::Combined,1,-1,-1,true,false,false,true,1499).action==Action::None);
    check(choose(Mode::Combined,1,-1,-1,true,false,false,true,1500).action==Action::Build);
    c.completions(Mode::Combined,{2,1,1600},{1,0,1300},200);matches[1].state=preview::State::Incorrect;
    check(choose(Mode::Combined,0,-1,-1,true,false,false,true,1900).action==Action::Build);
    c.reset();check(c.preferred==-1&&c.notBefore==0);
    check(choose(Mode::Build,1,0,0,false,false,false,true,2000).action==Action::Build);
    check(choose(Mode::Upgrade,1,0,0,true,false,false,true,2000).action==Action::Upgrade);
    check(choose(Mode::Upgrade,1,-1,-1,true,false,false,true,2000).action==Action::None);
    matches[0].state=preview::State::Complete;c.completions(Mode::Combined,{3,0,2100},{1,0,1300},200);
    check(choose(Mode::Combined,1,-1,-1,true,false,false,true,2200).action==Action::None);
    check(choose(Mode::Combined,1,-1,-1,true,false,false,true,2300).action==Action::Build);
    // Exercise actual result/replication pumps: their completion events must
    // identify the placed/upgraded index once, with neither path overlapping.
    auto bp=preview_app::file(L"input.blueprint.json");auto plans=preview::world(bp,{});auto twig=plans[0];twig.grade=0;
    silent_foundation::waiting=0;silent_foundation::waitingPiece=plans[0];silent_foundation::result.store(1);silent_foundation::enabled.store(true);
    silent_foundation::update(true,false,-1,{plans[0]},{{}},{twig},{},0);
    check(silent_foundation::waiting==-1&&silent_foundation::completion.serial==1&&silent_foundation::completion.index==0);
    alignas(8) unsigned char object[0x360]{},net[40]{};U networkObject=reinterpret_cast<U>(net),network=123;
    std::memcpy(object+0x88,&networkObject,8);std::memcpy(net+32,&network,8);
    silent_upgrade::waiting=0;silent_upgrade::waitingRequest.object=reinterpret_cast<U>(object);silent_upgrade::waitingRequest.network=network;silent_upgrade::waitingRequest.desired=plans[0];silent_upgrade::result.store(1);silent_upgrade::enabled.store(true);
    silent_upgrade::update(true,false,-1,{}, {},{plans[0]},{},0,{reinterpret_cast<U>(object)});
    check(silent_upgrade::waiting==-1&&silent_upgrade::completion.serial==1&&silent_upgrade::completion.index==0);
    c.reset();c.seenBuild=c.seenUpgrade=0;c.completions(Mode::Combined,silent_foundation::completion,silent_upgrade::completion,200,200);
    check(c.preferred==-1&&c.notBefore==silent_upgrade::completion.tick+200);
    setOpen(true);check(paused());setOpen(false);setAssistance(false);check(paused());setAssistance(true);
    const int oldDelay=handoffMs.load();setDelay(0);check(handoffMs.load()==oldDelay);
    setDelay(1);check(handoffMs.load()==1);setDelay(1000);check(handoffMs.load()==1000);
    setDelay(1001);check(handoffMs.load()==1000);setDelay(200);
    c.reset();c.seenBuild=c.seenUpgrade=0;matches[0].state=preview::State::NeedsUpgrade;
    c.completions(Mode::Combined,{1,0,3000},{},1);
    check(choose(Mode::Combined,1,0,0,true,false,false,true,3000).action==Action::None);
    check(choose(Mode::Combined,1,0,0,true,false,false,true,3001).action==Action::Upgrade);
    matches[0].state=preview::State::Complete;c.completions(Mode::Combined,{1,0,3000},{1,0,3100},1,1);
    check(choose(Mode::Combined,1,-1,-1,true,false,false,true,3100).action==Action::None);
    check(choose(Mode::Combined,1,-1,-1,true,false,false,true,3101).action==Action::Build);
    setMode(2);check(modeRequest.exchange(-1)==2);setMode(99);check(modeRequest.load()==-1);
    // A far-away preferred piece must never starve reachable work, and is
    // chosen again as soon as its reach/obstruction checks pass.
    c.reset();c.seenBuild=c.seenUpgrade=0;matches[0].state=preview::State::NeedsUpgrade;
    c.completions(Mode::Combined,{1,0,4000},{},1);
    for(ULONGLONG tick=4001;tick<4601;++tick){
        check(choose(Mode::Combined,1,-1,-1,true,false,false,true,tick).action==Action::Build);
        check(choose(Mode::Combined,1,1,-1,true,false,false,true,tick).target==1);
        check(choose(Mode::Combined,1,0,0,true,false,false,true,tick).target==0);
        check(choose(Mode::Combined,1,1,-1,true,true,false,true,tick).action==Action::None);
    }
    RetryWindow retry;retry.defer(5,1000);check(retry.blocked(5,1999)&&!retry.blocked(5,2000)&&!retry.blocked(4,1001));
    retry.observe(2000);retry.recheck(5,2000);
    check(retry.blocked(5,3000)&&!retry.blocked(4,3000)); // Time alone cannot retry an unknown submission.
    retry.observe(2001);check(retry.blocked(5,2999)&&!retry.blocked(5,3000));
    retry.observe(1999);check(!retry.blocked(5,3000)); // An older scan cannot replace the accepted one.
    retry.recheck(5,3000);check(retry.blocked(5,100000));retry.clear();check(!retry.blocked(5,3001));
    // User timing changes affect both retry paths. A cooldown already in
    // progress retains its deadline; a post-timeout scan is always mandatory.
    for(int cooldown:{100,250,1000,5000}){
        check(retry_settings::setCooldown(cooldown));retry.clear();
        check(retry.defer(3,1000)==cooldown);
        check(retry.blocked(3,999+cooldown)&&!retry.blocked(3,1000+cooldown));
        check(retry.recheck(3,2000)==cooldown);check(retry.blocked(3,2000+cooldown));
        retry.observe(2001);check(retry.blocked(3,1999+cooldown)&&!retry.blocked(3,2000+cooldown));
        retry_settings::setCooldown(100);check(retry.until.at(3)==2000+static_cast<ULONGLONG>(cooldown));
    }
    for(int confirmation:{500,1500,3000,10000}){
        check(retry_settings::setConfirmation(confirmation));
        check(!retry_settings::expired(1000,999+confirmation)&&retry_settings::expired(1000,1000+confirmation));
        check(!retry_settings::expired(0,100000)&&!retry_settings::expired(1000,999));
    }
    check(!retry_settings::setCooldown(99)&&!retry_settings::setCooldown(5001)&&retry_settings::cooldownMs.load()==100);
    check(!retry_settings::setConfirmation(499)&&!retry_settings::setConfirmation(10001)&&retry_settings::confirmationMs.load()==10000);
    retry_settings::reset();
    // Independent next-piece pause applies to all three modes, without
    // changing the Combined place-to-upgrade handoff.
    for(auto mode:{Mode::Build,Mode::Upgrade,Mode::Combined})for(int pause:{0,1,250,1000}){
        c.reset();c.seenBuild=c.seenUpgrade=0;
        c.completions(mode,mode==Mode::Build?Completion{1,0,5000}:Completion{},mode!=Mode::Build?Completion{1,0,5000}:Completion{},200,pause);
        check(choose(mode,1,1,-1,true,false,false,true,5000+pause).action!=Action::None);
        if(pause)check(choose(mode,1,1,-1,true,false,false,true,4999+pause).action==Action::None);
    }
    setPiecePause(0);setPiecePause(-1);check(piecePauseMs.load()==0);setPiecePause(1000);setPiecePause(1001);check(piecePauseMs.load()==1000);setPiecePause(0);
    std::cout<<"Combined placement/grade confirmation, handoff delay, preferred-piece reach, no overlapping requests, pause/failure/stale-data, mode and settings guards: failures="<<failures<<"\n";
    return failures?1:0;
}
