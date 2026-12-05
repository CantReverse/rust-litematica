#pragma once
#include "base_project.h"

namespace stage_placement {
// Show the largest saved stage for the initial site survey. Confirming an
// anchor changes only the selected blueprint, never its world transform.
struct Selection {
    std::size_t index=0;
    bool overview=false;
    void clear(){index=0;overview=false;}
    void load(const base_project::Project& project){index=project.stages.size()-1;overview=project.stages.size()>1;}
    bool confirm(bool locked){if(!overview||!locked)return false;overview=false;index=0;return true;}
};
}
