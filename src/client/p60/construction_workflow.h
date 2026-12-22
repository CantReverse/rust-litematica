#pragma once
#include "construction_controls.h"

namespace construction_workflow {
using Mode=construction_controls::Mode;
enum class Action {None,Build,Upgrade};
struct Decision {Action action=Action::None;int target=-1;const char* hint="Move near an unfinished piece";};
struct Coordinator {
    int preferred=-1;ULONGLONG notBefore=0;unsigned seenBuild=0,seenUpgrade=0;
    void reset(){preferred=-1;notBefore=0;}
    void completions(Mode mode,construction_controls::Completion placed,construction_controls::Completion upgraded,int delay,int piecePause=0) {
        if(placed.serial!=seenBuild){seenBuild=placed.serial;if(mode==Mode::Combined){preferred=placed.index;notBefore=placed.tick+static_cast<ULONGLONG>(delay);}else if(mode==Mode::Build)notBefore=placed.tick+static_cast<ULONGLONG>(piecePause);}
        if(upgraded.serial!=seenUpgrade){seenUpgrade=upgraded.serial;if(mode!=Mode::Build){if(preferred==upgraded.index)preferred=-1;notBefore=upgraded.tick+static_cast<ULONGLONG>(piecePause);}}
    }
    Decision choose(Mode mode,int build,int upgrade,int preferredUpgrade,const std::vector<preview::Match>& matches,
                    bool upgradeReady,bool busy,bool failed,bool allowed,ULONGLONG now) {
        if(!allowed)return {Action::None,-1,"Lock the preview, close the menu, then hold E"};
        if(failed)return {Action::None,-1,"Paused after an action failure; release E"};
        if(busy)return {Action::None,-1,"Waiting for the current piece to update"};
        if(mode!=Mode::Build&&!upgradeReady)return {Action::None,-1,"Upgrade binding unavailable; check console"};
        if(mode!=Mode::Combined&&now<notBefore)return {Action::None,-1,"Configured pause between pieces"};
        if(mode==Mode::Build)return {build>=0?Action::Build:Action::None,build,"Hold E to place nearby missing pieces"};
        if(mode==Mode::Upgrade)return {upgrade>=0?Action::Upgrade:Action::None,upgrade,"Hold E to upgrade nearby amber pieces"};
        if(preferred>=0) {
            if(static_cast<std::size_t>(preferred)>=matches.size())reset();
            else if(matches[preferred].state==preview::State::Complete)preferred=-1;
            else {
                if(now<notBefore)return {Action::None,preferred,"Brief pause before upgrading the new piece"};
                if(preferredUpgrade==preferred)return {Action::Upgrade,preferred,"Upgrading the new piece to its saved grade"};
                // The preferred upgrade is a priority, not a queue lock.
                // Reach, obstruction or retry eligibility can change while
                // moving. All unfinished grades remain in the world matcher.
                if(upgrade>=0)return {Action::Upgrade,upgrade,"New piece deferred; upgrading another reachable piece"};
                if(build>=0)return {Action::Build,build,"New piece deferred; placing another reachable piece"};
                return {Action::None,-1,"Move within reach; unfinished upgrades will be revisited"};
            }
        }
        if(now<notBefore)return {Action::None,-1,"Brief pause before the next piece"};
        if(upgrade>=0)return {Action::Upgrade,upgrade,"Upgrading the nearby piece to its saved grade"};
        return {build>=0?Action::Build:Action::None,build,"Placing the next piece, then upgrading it"};
    }
};
}
