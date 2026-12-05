// UI methods only. Commands and event payloads use the existing P42 interfaces.
    void navigate(int page) {tab=page;editInitialized=false;}
    void navigation(const Snapshot& state) {
        const bool shortPanel=windowSize.y<640;
        ui.PushFont(ui.Style().font,22);ui.Text("Litematica");ui.PopFont();
        quiet(shortPanel?"Build and capture":"Your building workspace");ui.Dummy({0,shortPanel?6.0f:compact?12.0f:18.0f});
        const auto nav=[&](int page,const char* label){
            ui.PushStyleVar(drizzy::UiStyleVar::ButtonTextAlign,{0,0.5f});
            ui.PushStyleColor(drizzy::UiColor::Button,tab==page?builder_ui::hover:builder_ui::sidebar);
            ui.PushStyleColor(drizzy::UiColor::Text,tab==page?builder_ui::accent:builder_ui::text);
            if(ui.Button(label,{-1,shortPanel?32.0f:compact?36.0f:42.0f}))navigate(page);
            tabRects[page]=rect(ui);ui.PopStyleColor(2);ui.PopStyleVar();
        };
        nav(0,"Build");nav(4,"Capture");ui.Dummy({0,shortPanel?4.0f:compact?10.0f:14.0f});ui.Separator();ui.Dummy({0,shortPanel?2.0f:6.0f});
        nav(1,"Blueprint library");nav(2,"Placement");nav(5,"Stages");
        ui.Dummy({0,shortPanel?4.0f:compact?10.0f:14.0f});ui.Separator();ui.Dummy({0,shortPanel?2.0f:6.0f});nav(3,"Keybinds");
        ui.Dummy({0,shortPanel?6.0f:compact?12.0f:20.0f});ui.TextColored(state.worldReady?builder_ui::success:builder_ui::warning,state.worldReady?"Client ready":"Waiting for client");
        ui.TextWrapped("Assistance pauses while this menu is open.");
    }
    void build(const Snapshot& state) {
        builder_ui::heading(ui,"Build","Choose how to construct and upgrade your placed blueprint.");
        if(!state.hasBlueprint){
            builder_ui::section(ui,"Start with a blueprint");
            ui.TextWrapped("Choose a saved design or capture an existing building, then position its guides in the world.");
            if(builder_ui::primary(ui,"Choose a blueprint"))navigate(1);
            if(ui.Button("Capture a building",{-1,36}))navigate(4);
            ui.Dummy({0,10});
        } else {
            ui.Text(builder_ui::fit(*ui.Style().font,state.activeName.empty()?"Active blueprint":state.activeName,15,ui.GetContentRegionAvail().x));
            ui.ProgressBar(state.total?static_cast<float>(state.complete)/state.total:0,{-1,8}," ");
            ui.TextF("%u of %u complete",state.complete,state.total);nextControl(230);
            ui.TextColored(state.incorrect?builder_ui::error:builder_ui::muted,std::to_string(state.upgrades)+" upgrades  /  "+std::to_string(state.incorrect)+" incorrect");
            ui.Dummy({0,8});
        }
        builder_ui::section(ui,"Construction mode");
        const char* modes[]{"Build only","Upgrade only","Build + upgrade"};
        const bool modeRow=ui.GetContentRegionAvail().x>=450;
        const float w=modeRow?(ui.GetContentRegionAvail().x-20)/3:ui.GetContentRegionAvail().x;
        for(int i=0;i<3;++i){
            if(i&&modeRow)ui.SameLine();ui.PushID(i);
            const bool active=static_cast<int>(state.mode)==i;
            ui.PushStyleColor(drizzy::UiColor::Button,active?builder_ui::hover:builder_ui::surface);
            ui.PushStyleColor(drizzy::UiColor::Text,active?builder_ui::accent:builder_ui::text);
            if(ui.Button(modes[i],{w,40}))construction_controls::setMode(i);
            modeRects[i]=rect(ui);ui.PopStyleColor(2);ui.PopID();
        }
        bool assist=construction_controls::assistance.load();
        if(ui.Checkbox("Construction assistance",&assist))construction_controls::setAssistance(assist);
        ui.TextColored(state.upgradeReady?builder_ui::success:builder_ui::warning,state.upgradeReady?"Saved-grade upgrades are ready":"Upgrades unavailable; see the startup console");
        builder_ui::section(ui,"Timing");
        ui.PushStyleVar(drizzy::UiStyleVar::CellPadding,{0,0});
        const int timingColumns=twoColumns()?2:1;
        if(ui.BeginTable("ConstructionTiming",timingColumns)){
        ui.TableNextColumn();
        ui.Text("Place to upgrade");int delay=construction_controls::handoffMs.load();ui.SetNextItemWidth(timingWidth(80));
        if(ui.SliderInt("##handoff",&delay,1,1000,"%d ms"))construction_controls::setDelay(delay);
        delayRect=rect(ui);ui.SameLine();
        if(ui.Button("-1",{40,0}))construction_controls::setDelay((std::max)(1,delay-1));minusRect=rect(ui);ui.SameLine();
        if(ui.Button("+1",{40,0}))construction_controls::setDelay((std::min)(1000,construction_controls::handoffMs.load()+1));plusRect=rect(ui);
        ui.TableNextColumn();
        ui.Text("Between pieces");int pause=construction_controls::piecePauseMs.load();ui.SetNextItemWidth(timingWidth(80));
        if(ui.SliderInt("##pause",&pause,0,1000,"%d ms"))construction_controls::setPiecePause(pause);
        pauseRect=rect(ui);ui.SameLine();
        if(ui.Button("-1##pause",{40,0}))construction_controls::setPiecePause((std::max)(0,pause-1));pauseMinusRect=rect(ui);ui.SameLine();
        if(ui.Button("+1##pause",{40,0}))construction_controls::setPiecePause((std::min)(1000,construction_controls::piecePauseMs.load()+1));pausePlusRect=rect(ui);
        ui.EndTable();}ui.PopStyleVar();
        quiet("After confirmation. Set between pieces to 0 for no added delay.");
        builder_ui::section(ui,"Retry timing");
        ui.SameLine(0,24);
        if(ui.Button("Reset defaults##retry",{140,32}))retry_settings::reset();retryResetRect=rect(ui);
        if(retry_settings::saveFailed.load()){nextControl(180);ui.TextColored(builder_ui::warning,"Could not save. Retrying.");retryStatusRect=rect(ui);}
        ui.PushStyleVar(drizzy::UiStyleVar::CellPadding,{0,0});
        if(ui.BeginTable("RetryTiming",timingColumns)){
        ui.TableNextColumn();
        ui.Text("Confirmation wait");
        if(ui.IsItemHovered())ui.SetTooltip("Wait for the piece or saved grade to appear. Allow more time on laggy servers.");
        int confirmation=retry_settings::confirmationMs.load();ui.SetNextItemWidth(timingWidth(112));
        if(ui.SliderInt("##confirmation",&confirmation,retry_settings::minConfirmation,retry_settings::maxConfirmation,"%d ms"))retry_settings::setConfirmation(confirmation);
        confirmationRect=rect(ui);ui.SameLine();
        if(ui.Button("-100##confirmation",{56,0}))retry_settings::setConfirmation((std::max)(retry_settings::minConfirmation,confirmation-100));confirmationMinusRect=rect(ui);ui.SameLine();
        if(ui.Button("+100##confirmation",{56,0}))retry_settings::setConfirmation((std::min)(retry_settings::maxConfirmation,retry_settings::confirmationMs.load()+100));confirmationPlusRect=rect(ui);
        ui.TableNextColumn();
        ui.Text("Retry cooldown");int cooldown=retry_settings::cooldownMs.load();ui.SetNextItemWidth(timingWidth(112));
        if(ui.SliderInt("##retry",&cooldown,retry_settings::minCooldown,retry_settings::maxCooldown,"%d ms"))retry_settings::setCooldown(cooldown);
        retryRect=rect(ui);ui.SameLine();
        if(ui.Button("-100##retry",{56,0}))retry_settings::setCooldown((std::max)(retry_settings::minCooldown,cooldown-100));retryMinusRect=rect(ui);ui.SameLine();
        if(ui.Button("+100##retry",{56,0}))retry_settings::setCooldown((std::min)(retry_settings::maxCooldown,retry_settings::cooldownMs.load()+100));retryPlusRect=rect(ui);
        ui.EndTable();}ui.PopStyleVar();
        char retryHint[160]{};std::snprintf(retryHint,sizeof(retryHint),"Unconfirmed: %.1f s + world check. Keep holding your construction key.",static_cast<double>(retry_settings::confirmationMs.load()+retry_settings::cooldownMs.load())/1000);ui.TextWrapped(retryHint);
        builder_ui::section(ui,"In the world");
        ui.TextWrapped(state.stage);
        if(ui.Button("Adjust placement",{180,34}))navigate(2);nextControl(150);
        bool show=state.visible;if(ui.Checkbox("Show guides",&show))construction_controls::command(construction_controls::Visibility);
    }
    void extraction(const Snapshot& state) {
        builder_ui::heading(ui,"Capture a building","Preview the selection, review the highlights, then save your base.");
        ui.Checkbox("Select connected building",&captureConnected);
        if(captureConnected){ui.Checkbox("Include nearby sections (floorstacked)",&captureNearby);nearbyRect=rect(ui);}
        if(captureConnected&&captureNearby){
            ui.SetNextItemWidth((std::min)(220.0f,ui.GetContentRegionAvail().x-130));ui.SliderFloat("Section gap",&captureGap,.05f,1,"%.2f m");sectionGapRect=rect(ui);
            quiet("Joins close floor/foundation sections for capture. Review every highlighted section.");
        }
        if(!captureConnected||captureNearby){ui.SetNextItemWidth((std::min)(220.0f,ui.GetContentRegionAvail().x-130));ui.SliderFloat(captureConnected?"Search radius":"Selection radius",&captureRadius,1,200,"%.0f m");captureRadiusRect=rect(ui);}
        if(state.project)ui.Checkbox("Use locked project origin",&captureAtProject);
        ui.BeginDisabled(state.busy);
        if(state.extraction?ui.Button("Refresh selection",{-1,36}):builder_ui::primary(ui,"Preview building"))captureEvent(blueprint_library::EventKind::ExtractPreview);
        extractionPreviewRect=rect(ui);ui.EndDisabled();
        if(state.extraction){
            ui.TextF("%zu building pieces + %zu deployables",state.extraction->size(),state.extractionDeployables?state.extractionDeployables->size():0);
            ui.TextColored(builder_ui::warning,"Material surfaces / Yellow bands: capture / Green: origin");
        }else quiet("No selection yet. Start a preview to see what will be saved.");
        if(!state.extractionMessage.empty())ui.TextWrapped(state.extractionMessage);
        const bool selectionChanged=state.extraction&&(state.extractionConnected!=captureConnected||state.extractionNearby!=(captureConnected&&captureNearby)||((!captureConnected||captureNearby)&&std::abs(state.extractionRadius-captureRadius)>.001)||(captureConnected&&captureNearby&&std::abs(state.extractionGap-captureGap)>.0001));
        if(selectionChanged)ui.TextWrapped("Selection options changed. Refresh selection before saving.");
        builder_ui::section(ui,"Save selection");
        ui.SetNextItemWidth((std::max)(160.0f,ui.GetContentRegionAvail().x-110));ui.InputText("Base name",&projectTitle);
        ui.SetNextItemWidth((std::max)(160.0f,ui.GetContentRegionAvail().x-110));ui.InputText("Stage name",&stageTitle);
        ui.BeginDisabled(!state.extraction||state.busy||selectionChanged);
        const float half=(ui.GetContentRegionAvail().x-10)/2;
        if(builder_ui::primary(ui,"Save blueprint JSON",{half,36}))captureEvent(blueprint_library::EventKind::SavePlain);ui.SameLine();
        if(ui.Button("Create staged base",{half,36}))captureEvent(blueprint_library::EventKind::SaveProject);saveProjectRect=rect(ui);
        ui.BeginDisabled(!state.project||!state.extractionProjectOrigin);
        if(ui.Button("Append to active base",{-1,34}))captureEvent(blueprint_library::EventKind::AppendStage);appendStageRect=rect(ui);ui.EndDisabled();ui.EndDisabled();
        if(ui.Button("Finish / cancel capture",{-1,34}))captureEvent(blueprint_library::EventKind::ExtractCancel);extractionCancelRect=rect(ui);
        ui.Dummy({0,8});ui.TextWrapped("Only loaded pieces are saved. Walk around large bases and refresh. Review highlights: touching structures may be included.");
        if(ui.CollapsingHeader("Selection details")){
            ui.TextWrapped(captureConnected?(captureNearby?"Nearby sections join connected components whose floor/foundation footprints are within Section gap. Search radius limits contact searches; each joined section is captured in full. Nearby unrelated structures may be included.":"Connected sockets define the selection, including existing jump-up floors. Enable nearby sections for floorstacked bunkers. The 15 m search finds only the starting foundation."):"Radius selection may include separate nearby buildings.");
            ui.TextWrapped("Captures TCs, furnaces, workbenches, large/small boxes and storage barrels. Up to 2,048 building pieces and 2,048 deployables. No skins, contents or automatic deployable placement.");
            ui.TextWrapped("Connected mode includes deployables above the selected floors. Use radius mode for outdoor items. Blue bands mark saved deployable models.");
        }
    }
    void stages(const Snapshot& state) {
        builder_ui::heading(ui,"Build stages","Grow from Starter to the full base, keeping the same anchor.");
        stageRects.clear();
        if(!state.project){
            builder_ui::section(ui,"No staged base loaded");ui.TextWrapped("Choose a staged base from your library, or capture a building to create one. Plain blueprint JSON files also remain supported.");
            if(builder_ui::primary(ui,"Open blueprint library"))navigate(1);
            if(ui.Button("Capture a staged base",{-1,36}))navigate(4);return;
        }
        ui.TextWrapped(state.project->name);if(!state.projectMessage.empty())ui.TextWrapped(state.projectMessage);
        if(state.placementOverview)ui.TextColored(builder_ui::warning,"Site preview active. Lock or snap in Placement to begin Starter.");
        ui.Dummy({0,8});ui.BeginDisabled(state.busy||state.placementOverview);
        for(std::size_t i=0;i<state.project->stages.size();++i){
            const auto& s=state.project->stages[i];ui.PushID(static_cast<int>(i));
            const bool selected=i==state.selectedStage;
            ui.PushStyleVar(drizzy::UiStyleVar::ButtonTextAlign,{0,0.5f});
            ui.PushStyleColor(drizzy::UiColor::Text,selected?builder_ui::accent:builder_ui::text);
            ui.PushStyleColor(drizzy::UiColor::Button,selected?builder_ui::hover:builder_ui::surface);
            const auto label=std::to_string(i+1)+"   "+s.name+"   /   "+std::to_string(s.blueprint.pieces.size())+" pieces"+(selected?"   (active)":"");
            if(ui.Button(builder_ui::fit(*ui.Style().font,label,15,ui.GetContentRegionAvail().x-24),{-1,48})){blueprint_library::Event e{blueprint_library::EventKind::SelectStage,{},{},0};e.stageIndex=i;blueprint_library::post(e);}
            stageRects.push_back(rect(ui));ui.PopStyleColor(2);ui.PopStyleVar();ui.PopID();
        }
        ui.EndDisabled();builder_ui::section(ui,"Add an expansion");
        ui.TextWrapped("Keep this base aligned to its original foundation and lock the preview. Capture with the locked project origin, review the pieces, then append your next stage.");
        if(builder_ui::primary(ui,"Capture next stage")){tab=4;captureAtProject=true;stageTitle="Expansion "+std::to_string(state.project->stages.size());}
        quiet("Stages retain earlier pieces and grades. Only missing work is targeted.");
    }
    void gallery(const Snapshot& state) {
        builder_ui::heading(ui,"Blueprint library","Choose a design to preview and build, or capture one of your own.");
        if(ui.Button("Browse JSON",{130,34}))construction_controls::command(construction_controls::Import);ui.SameLine();
        if(ui.Button("Refresh",{90,34}))blueprint_library::post({blueprint_library::EventKind::Refresh,{},{},0});ui.SameLine();
        if(ui.Button("Remove guides",{140,34}))blueprint_library::post({blueprint_library::EventKind::Clear,{},{},0});
        quiet("Materials: Twig / Wood / Stone / Metal / HQM");
        galleryRects.clear();previewRects.clear();
        if(!state.library){ui.Dummy({0,20});ui.Text("Scanning your blueprint folder...");return;}
        const auto& library=*state.library;
        if(!library.error.empty()){ui.PushStyleColor(drizzy::UiColor::Text,builder_ui::error);ui.TextWrapped(library.error);ui.PopStyleColor();}
        const bool hasDeployables=selectedBlueprint>=0&&static_cast<std::size_t>(selectedBlueprint)<library.entries.size()&&library.entries[selectedBlueprint].deployables>0;
        const float galleryHeight=(std::max)(compact?224.0f:270.0f,ui.GetContentRegionAvail().y-(hasDeployables?202:178));
        ui.PushStyleVar(drizzy::UiStyleVar::WindowPadding,{0,4});
        if(ui.BeginChild("Blueprint cards",{0,galleryHeight},false)){
            if(library.entries.empty()){
                builder_ui::section(ui,"Your next base starts here");ui.TextWrapped("Browse for a blueprint JSON file, or use Capture to save a building from the world.");
                if(ui.Button("Open capture",{180,36}))navigate(4);
            }
            const int columns=(std::clamp)(static_cast<int>((ui.GetContentRegionAvail().x+12)/272),1,4);galleryColumns=columns;
            const float cardWidth=(ui.GetContentRegionAvail().x-12*(columns-1))/columns;
            const float imageHeight=(std::min)((cardWidth-24)*190/300,compact?150.0f:220.0f),cardHeight=imageHeight+66;
            for(std::size_t i=0;i<library.entries.size();++i){
                const auto& e=library.entries[i];ui.PushID(static_cast<int>(i));
                if(ui.InvisibleButton("Preview card",{cardWidth,cardHeight}))selectedBlueprint=static_cast<int>(i);
                const auto r=rect(ui);galleryRects.push_back(r);auto& draw=ui.WindowDrawList();const bool selected=static_cast<int>(i)==selectedBlueprint;
                draw.AddRectFilled(r,ui.IsItemHovered()?builder_ui::hover:builder_ui::surface,6);
                if(selected)draw.AddRect(r,builder_ui::accent,6,1.5f);
                const float scale=(std::min)((cardWidth-24)/300,imageHeight/190);
                const float ox=r.min.x+(cardWidth-300*scale)/2,oy=r.min.y+8;
                const bool hasModel=i<modelThumbnails.size()&&modelThumbnails[i]!=drizzy::kNoTexture;
                const drizzy::Rect previewRect{{r.min.x+8,oy},{r.max.x-8,oy+imageHeight}};previewRects.push_back(previewRect);
                if(ui.IsItemHovered()&&previewRect.Contains(ui.Input().mousePos)&&!e.models.empty())hoveredPreview=static_cast<int>(i);
                if(hasModel)draw.AddImage(modelThumbnails[i],{{ox,oy},{ox+300*scale,oy+190*scale}});
                else for(const auto& f:e.thumbnail){
                    std::vector<drizzy::Vec2> points;for(auto v:f.points)points.push_back({ox+static_cast<float>(v.x)*scale,oy+static_cast<float>(v.y)*scale});
                    draw.AddConvexPolyFilled(points.data(),static_cast<uint32_t>(points.size()),builder_ui::thumbnailFill(f.shade));
                    draw.AddPolyline(points.data(),static_cast<uint32_t>(points.size()),builder_ui::previewEdge,.7f,true);
                }
                if(e.error.empty()&&e.thumbnail.empty()&&e.models.empty())draw.AddText(*ui.Style().font,13,{r.min.x+14,r.min.y+74},builder_ui::muted,"Foundations hidden in preview");
                draw.AddText(*ui.Style().font,16,{r.min.x+14,r.min.y+imageHeight+18},builder_ui::text,builder_ui::fit(*ui.Style().font,e.title,16,cardWidth-28));
                const auto detail=e.error.empty()?std::to_string(e.pieces)+" pieces  /  "+(e.staged?std::to_string(e.stages)+" stages":std::to_string(e.foundations)+" foundations"):"Invalid JSON; select for details";
                draw.AddText(*ui.Style().font,13,{r.min.x+14,r.min.y+imageHeight+43},e.error.empty()?builder_ui::muted:builder_ui::error,builder_ui::fit(*ui.Style().font,detail,13,cardWidth-28));
                ui.PopID();if((i+1)%columns!=0&&i+1<library.entries.size())ui.SameLine(0,12);
            }
        }ui.EndChild();ui.PopStyleVar();
        if(selectedBlueprint>=0&&static_cast<std::size_t>(selectedBlueprint)<library.entries.size()){
            const auto& e=library.entries[selectedBlueprint];ui.Text(builder_ui::fit(*ui.Style().font,e.title,15,ui.GetContentRegionAvail().x));
            if(!e.error.empty()){ui.PushStyleColor(drizzy::UiColor::Text,builder_ui::error);ui.TextWrapped(e.error);ui.PopStyleColor();}
            ui.BeginDisabled(!e.error.empty()||state.busy);
            if(builder_ui::primary(ui,"Use selected blueprint"))blueprint_library::post({blueprint_library::EventKind::Select,e.path,{},0});useBlueprintRect=rect(ui);ui.EndDisabled();
            if(e.staged)quiet("Preview shows the final stage. Lock placement to begin Starter.");
            if(e.deployables)ui.TextF("%u saved deployables (capture only; place manually)",e.deployables);
            quiet("Hover a preview to turn it. Foundations stay hidden.");
            if(e.pieces-e.foundations>512)quiet("Preview shows up to 512 non-foundation pieces.");
        }
        if(ui.CollapsingHeader("Library location"))ui.TextWrapped(blueprint_library::utf8(library.directory.wstring()));
    }
    void transform(const Snapshot& state) {
        builder_ui::heading(ui,"Placement","Position your guides, then lock the anchor before building.");
        int transparency=ghost_settings::transparency.load();
        ui.Text("Ghost transparency");ui.SetNextItemWidth((std::min)(300.0f,ui.GetContentRegionAvail().x-110));
        if(ui.SliderInt("##ghost-transparency",&transparency,0,90,"%d%%"))ghost_settings::setTransparency(transparency);
        transparencyRect=rect(ui);ui.SameLine();
        if(ui.Button("Reset",{80,0}))ghost_settings::setTransparency(ghost_settings::defaultTransparency);transparencyResetRect=rect(ui);
        quiet("0% solid / 90% faint. Active target stays highlighted.");
        if(ghost_settings::saveFailed.load())ui.TextWrapped("Display settings could not be saved. Changes apply for this session.");
        ui.Dummy({0,6});
        if(!state.hasBlueprint){ui.TextWrapped("Choose a blueprint from your library to begin placing it.");if(builder_ui::primary(ui,"Open blueprint library"))navigate(1);return;}
        ui.Text(builder_ui::fit(*ui.Style().font,state.activeName,15,ui.GetContentRegionAvail().x));
        ui.TextColored(state.locked?builder_ui::success:builder_ui::warning,state.locked?"Anchor locked":"Anchor unlocked");
        const bool placementRow=ui.GetContentRegionAvail().x>=540;
        const float third=placementRow?(ui.GetContentRegionAvail().x-20)/3:ui.GetContentRegionAvail().x;
        if(ui.Button("Follow view",{third,36}))construction_controls::command(construction_controls::Follow);if(placementRow)ui.SameLine();
        if(ui.Button("Snap to foundation",{third,36}))construction_controls::command(construction_controls::Snap);if(placementRow)ui.SameLine();
        if(ui.Button(state.locked?"Unlock anchor":"Lock anchor",{third,36}))construction_controls::command(construction_controls::Lock);
        const float rotationWidth=placementRow?third:(ui.GetContentRegionAvail().x-10)/2;
        if(ui.Button("Rotate left",{rotationWidth,34}))construction_controls::command(construction_controls::Reverse);ui.SameLine();
        if(ui.Button("Rotate right",{rotationWidth,34}))construction_controls::command(construction_controls::Rotate);if(placementRow)ui.SameLine();
        bool show=state.visible;if(ui.Checkbox("Show guides",&show))construction_controls::command(construction_controls::Visibility);
        builder_ui::section(ui,"Exact position");
        if(!editInitialized||editingName!=state.activeName){editPosition[0]=static_cast<float>(state.position.x);editPosition[1]=static_cast<float>(state.position.y);editPosition[2]=static_cast<float>(state.position.z);editYaw=static_cast<float>(state.yaw);editingName=state.activeName;editInitialized=true;}
        const float fieldWidth=(std::min)(420.0f,ui.GetContentRegionAvail().x-145);
        ui.SetNextItemWidth(fieldWidth);ui.InputFloat("World X",&editPosition[0],"%.3f");xRect=rect(ui);
        ui.SetNextItemWidth(fieldWidth);ui.InputFloat("World Y / height",&editPosition[1],"%.3f");
        ui.SetNextItemWidth(fieldWidth);ui.InputFloat("World Z",&editPosition[2],"%.3f");
        ui.SetNextItemWidth(fieldWidth);ui.InputFloat("Yaw / degrees",&editYaw,"%.2f");
        if(ui.Button("-90 degrees"))editYaw-=90;nextControl(110);if(ui.Button("+90 degrees"))editYaw+=90;nextControl(180);if(ui.Button("Read current anchor"))editInitialized=false;
        const bool valid=std::isfinite(editPosition[0])&&std::isfinite(editPosition[1])&&std::isfinite(editPosition[2])&&std::isfinite(editYaw)&&std::abs(editPosition[0])<=100000&&std::abs(editPosition[1])<=100000&&std::abs(editPosition[2])<=100000;
        ui.BeginDisabled(!valid||state.busy);
        if(builder_ui::primary(ui,"Apply position and lock"))blueprint_library::post({blueprint_library::EventKind::Transform,{}, {editPosition[0],editPosition[1],editPosition[2]},editYaw});applyTransformRect=rect(ui);ui.EndDisabled();
        if(!valid){ui.PushStyleColor(drizzy::UiColor::Text,builder_ui::error);ui.TextWrapped("Enter finite coordinates between -100,000 and 100,000.");ui.PopStyleColor();}
        if(state.busy)ui.TextWrapped("Waiting for the active request before changing the anchor.");
        char anchorText[192]{};std::snprintf(anchorText,sizeof(anchorText),"Current anchor: %.3f / %.3f / %.3f   |   %.2f degrees",state.position.x,state.position.y,state.position.z,state.yaw);ui.TextWrapped(anchorText);
        quiet("Moves guides only. Rotation is around the anchor.");
    }
    void keybinds() {
        builder_ui::heading(ui,"Keybinds","Choose a binding, then press a key. Ctrl, Shift and Alt are supported.");
        if(ui.Button("Restore defaults",{160,34}))construction_keys::reset();nextControl(230);quiet("Esc cancels  /  Backspace clears");
        quiet("Keep Num Lock on for numpad shortcuts.");
        {std::lock_guard<std::mutex> lock(construction_keys::mutex);if(!construction_keys::notice.empty())ui.TextWrapped(construction_keys::notice);}
        ui.Dummy({0,4});
        if(ui.BeginChild("Bindings",{0,0},false)){
            for(int i=0;i<construction_keys::Count;++i){
                ui.PushID(i);const bool capturing=construction_keys::capturing.load()==i;
                const auto binding=capturing?"Press a key...":construction_keys::label(construction_keys::bindings[i].load());
                ui.PushStyleColor(drizzy::UiColor::Text,capturing?builder_ui::accent:builder_ui::text);
                if(ui.Button(binding,{150,32}))construction_keys::capturing.store(i);keyRects[i]=rect(ui);ui.PopStyleColor();
                ui.SameLine();ui.AlignTextToFramePadding();ui.Text(construction_keys::names[i]);ui.PopID();
            }
        }ui.EndChild();
    }
