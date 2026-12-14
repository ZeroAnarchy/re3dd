#pragma once
// Included by mod_menu_ui.h in namespace re3menu, after Host and Gfx.
// This is a snapshot of the state already read by the menu. A test must
// not poll a second time, modify bindings, or consume the game's actions.
struct PadSource {
    virtual ~PadSource() {}
    virtual int Count() = 0;
    virtual int Type(int ofs) = 0;    // DIDFT type at a DIJOYSTATE offset
    virtual int Value(int ofs) = 0;   // axis -1000..1000, button != 0, POV 0..35999 or low word FFFF at rest
    virtual void Refresh() = 0;
};

inline const wchar_t* TestPadText(bool ru) { return ru ? L"\u041f\u0440\u043e\u0432\u0435\u0440\u043a\u0430 \u0433\u0435\u0439\u043c\u043f\u0430\u0434\u0430" : L"Test gamepad"; }
inline const wchar_t* RestorePadText(bool ru) { return ru ? L"\u0412\u043e\u0441\u0441\u0442\u0430\u043d\u043e\u0432\u0438\u0442\u044c \u0433\u0435\u0439\u043c\u043f\u0430\u0434" : L"Restore gamepad"; }
inline const wchar_t* RestorePadResult(bool ru, int result) {
    switch (result) {
    case 0: return ru ? L"\u0418\u0433\u0440\u0430 \u043d\u0435 \u0432\u0438\u0434\u0438\u0442 \u0433\u0435\u0439\u043c\u043f\u0430\u0434. \u041f\u0440\u043e\u0432\u0435\u0440\u044c\u0442\u0435 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435." : L"No gamepad detected. Check the connection.";
    case 1: return ru ? L"\u0412\u0432\u043e\u0434 \u043e\u0431\u043d\u043e\u0432\u043b\u0451\u043d. \u041f\u0440\u043e\u0432\u0435\u0440\u044c\u0442\u0435 \u043a\u043d\u043e\u043f\u043a\u0438." : L"Input refreshed. Test the buttons.";
    case 2: return ru ? L"\u0417\u0430\u043f\u0440\u043e\u0448\u0435\u043d\u043e \u0432\u043e\u0441\u0441\u0442\u0430\u043d\u043e\u0432\u043b\u0435\u043d\u0438\u0435 \u0432\u0432\u043e\u0434\u0430." : L"Input recovery requested.";
    default: return ru ? L"\u041d\u0435 \u0443\u0434\u0430\u043b\u043e\u0441\u044c \u043e\u0431\u043d\u043e\u0432\u0438\u0442\u044c \u0432\u0432\u043e\u0434. \u041f\u0440\u043e\u0432\u0435\u0440\u044c\u0442\u0435 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435." : L"Could not refresh input. Check the connection.";
    }
}

struct PadTest {
    int devices = 0, health = 0, backup = 0;
    bool sharedDpad = false, seenNativeInput = false;
    int value[80]{};
    bool present[80]{};
    bool action[kActions + kModActions]{}, conflict = false, active = false, available = false;
    DWORD holdStart = 0;
    bool holding = false;
    static constexpr DWORD kBackHold = 1000;
    bool Matches(PadBind b) const {
        if (!b.Valid() || b.ofs >= 80 || !present[b.ofs]) return false;
        const int v = value[b.ofs];
        switch (KindOf(b.ofs)) {
        case PadKind::Axis: return b.val < 0 ? v < b.val : b.val > 0 && v > b.val;
        case PadKind::Button: return v != 0;
        case PadKind::Pov: return v >= 0 && v == b.val;
        default: return false;
        }
    }
    // Evaluate the actual saved mappings with the game's thresholds. Simultaneous
    // actions from different physical buttons (e.g. a diagonal + run) are normal.
    void Read(PadSource& src, Host& host, bool mirrored, DWORD now) {
        const int before = devices;
        devices = src.Count();
        backup = host.BackupSlot();
        health = host.PadHealth();
        if (before != devices || backup || !devices) seenNativeInput = false;
        sharedDpad = mirrored;
        active = available = conflict = false;
        std::fill_n(action, kActions + kModActions, false);
        std::fill_n(present, 80, false);
        std::fill_n(value, 80, 0);
        // Native health describes the last recovery attempt. The game may
        // have reacquired since then. A successful button press supersedes
        // that old result, whereas XInput returns status for this very poll.
        if (devices > 0 && (!backup || health == 1 || health == 3)) {
            for (int o = 0; o < 80; o += o < 48 ? 4 : 1) {
                const int t = src.Type(o);
                if (!(t & (o < 32 ? 3 : o < 48 ? 0x10 : 0x0c))) continue;
                present[o] = available = true;
                const int v = src.Value(o);
                if (o < 32) {
                    value[o] = (std::max)(-1000, (std::min)(1000, v));
                    if (std::abs(value[o]) > 500) active = true;
                } else if (o < 48) {
                    value[o] = v >= 0 && v < 36000 ? v : -1;
                    if (value[o] >= 0) active = true;
                } else if (v) { value[o] = 1; active = true; }
            }
            int bound[80]{};
            const auto mark = [&](PadBind b, int a) {
                if (!Matches(b)) return;
                if (bound[b.ofs] && bound[b.ofs] != a + 1) conflict = true;
                bound[b.ofs] = a + 1;
                action[a] = active = true;
            };
            const auto& native = host.Native();
            for (int a : kMenuOrder) for (PadBind b : native.pad[a]) mark(b, a);
            for (int m = 0; m < kModActions; ++m) mark(host.Mod(m).pad, kActions + m);
            if (!backup && active) seenNativeInput = true;
            if (seenNativeInput) health = 1;
            if (health <= 0 || health == 2) available = false;
        }
        const bool back = value[49] != 0;
        if (back && !holding) holdStart = now;
        holding = back;
    }
    bool Back(DWORD now) const { return holding && now - holdStart >= kBackHold; }

    void Draw(Gfx& g, bool ru, float x, float y, float width, float s, DWORD now) const {
        constexpr DWORD gold = 0xffc9a35au, dim = 0xff9499a2u, text = 0xffeae4d6u;
        constexpr DWORD good = 0xff9fdc9fu, warn = 0xffff907du, bar = 0xff353940u;
        const float right = x + width;
        const auto* message = ru ? L"\u041d\u0430\u0436\u043c\u0438\u0442\u0435 \u043a\u043d\u043e\u043f\u043a\u0443 \u0438\u043b\u0438 \u043e\u0442\u043a\u043b\u043e\u043d\u0438\u0442\u0435 \u0441\u0442\u0438\u043a" : L"Press a button or move a stick";
        DWORD tone = text;
        if (health == 2) message = ru ? L"\u041e\u0442\u043f\u0443\u0441\u0442\u0438\u0442\u0435 \u0441\u0442\u0438\u043a\u0438 \u0438 \u043a\u043d\u043e\u043f\u043a\u0438" : L"Release the sticks and buttons";
        else if (backup && !health) { message = ru ? L"\u0413\u0435\u0439\u043c\u043f\u0430\u0434 XInput \u043e\u0442\u043a\u043b\u044e\u0447\u0451\u043d" : L"XInput gamepad disconnected"; tone = warn; }
        else if (health < 0) { message = ru ? L"\u041e\u0448\u0438\u0431\u043a\u0430 \u0447\u0442\u0435\u043d\u0438\u044f \u0433\u0435\u0439\u043c\u043f\u0430\u0434\u0430" : L"Gamepad read error"; tone = warn; }
        else if (!devices) { message = ru ? L"\u0418\u0433\u0440\u0430 \u043d\u0435 \u0432\u0438\u0434\u0438\u0442 \u0433\u0435\u0439\u043c\u043f\u0430\u0434" : L"No gamepad detected"; tone = warn; }
        else if (!available) { message = ru ? L"\u041d\u0435\u0442 \u0434\u0430\u043d\u043d\u044b\u0445 \u043e\u0442 \u0433\u0435\u0439\u043c\u043f\u0430\u0434\u0430" : L"No gamepad data"; tone = warn; }
        else if (active) { message = ru ? L"\u0415\u0441\u0442\u044c \u0441\u0438\u0433\u043d\u0430\u043b" : L"Input detected"; tone = good; }
        const int nPads = backup && !health ? 0 : devices;
        std::wstring count = std::to_wstring(nPads) + (ru ? (nPads==1 ? L" \u0433\u0435\u0439\u043c\u043f\u0430\u0434" : nPads>1 && nPads<5 ? L" \u0433\u0435\u0439\u043c\u043f\u0430\u0434\u0430" : L" \u0433\u0435\u0439\u043c\u043f\u0430\u0434\u043e\u0432") :
                                                          (nPads==1 ? L" gamepad" : L" gamepads"));
        if (backup) count += L"     \u2022     XInput " + std::to_wstring(backup);
        else if (devices) count += ru ? L"     \u2022     \u0421\u043b\u043e\u0442 1" : L"     \u2022     Slot 1";
        g.Text(count, x, y + 4*s, 25*s, text, 0, width*0.4f);
        g.Text(message, right, y + 4*s, 25*s, tone, 2, width*0.59f, true);

        // Two centred bipolar gauges per stick. Limited to integer percent
        // to bound the texture cache even under continuously moving inputs.
        const float half = (width - 56*s)*0.5f;
        const auto axis = [&](float left, float cy, int ofs, const wchar_t* label) {
            const int percent = int(std::lround(value[ofs] / 10.f));
            const float start = left + 42*s, end = left + half - 101*s, mid = (start + end)*0.5f;
            const float v = mid + value[ofs]*(end - start)*0.0005f;
            g.Text(label, left, cy-15*s, 23*s, dim);
            g.Rect(start, cy-4*s, end, cy+4*s, bar);
            if (present[ofs]) {
                g.Rect((std::min)(mid,v), cy-4*s, (std::max)(mid,v), cy+4*s, gold);
                g.Rect(v-2*s, cy-9*s, v+2*s, cy+9*s, text);
            }
            g.Text(present[ofs] ? std::to_wstring(percent)+L" %" : L"\u2014", left+half, cy-15*s, 23*s, present[ofs] ? text : dim, 2);
        };
        const float second = x + half + 56*s;
        g.Text(ru ? L"\u041b\u0415\u0412\u042b\u0419 \u0421\u0422\u0418\u041a" : L"LEFT STICK", x, y+65*s, 20*s, gold, 0, half, true);
        g.Text(ru ? L"\u041f\u0420\u0410\u0412\u042b\u0419 \u0421\u0422\u0418\u041a" : L"RIGHT STICK", second, y+65*s, 20*s, gold, 0, half, true);
        axis(x, y+122*s, 0, L"X"); axis(x, y+170*s, 4, L"Y");
        axis(second, y+122*s, 12, L"X"); axis(second, y+170*s, 16, L"Y");

        g.Text(ru ? L"\u041a\u0420\u0415\u0421\u0422\u041e\u0412\u0418\u041d\u0410 (POV)" : L"D-PAD (POV)", x, y+219*s, 20*s, gold, 0, half, true);
        static constexpr const wchar_t* directions[] = {L"\u2191", L"\u2197", L"\u2192", L"\u2198", L"\u2193", L"\u2199", L"\u2190", L"\u2196"};
        const int hat = present[32] ? value[32] : -1;
        const auto* pov = hat >= 0 ? directions[((hat+2250)/4500)%8] : (present[32] ? (ru ? L"\u041d\u0435\u0439\u0442\u0440\u0430\u043b\u044c" : L"Neutral") : L"\u2014");
        g.Text(pov, x+half, y+(hat>=0 ? 208 : 215)*s, (hat>=0 ? 34 : 24)*s, hat>=0 ? good : dim, 2);
        if (sharedDpad && available)
            g.Text(ru ? L"\u041a\u0440\u0435\u0441\u0442\u043e\u0432\u0438\u043d\u0430 \u0434\u0443\u0431\u043b\u0438\u0440\u0443\u0435\u0442 \u043e\u0441\u0438 \u043b\u0435\u0432\u043e\u0433\u043e \u0441\u0442\u0438\u043a\u0430" : L"D-pad also drives the left stick axes", second, y+218*s, 21*s, dim, 0, half);

        g.Text(ru ? L"\u041a\u041d\u041e\u041f\u041a\u0418" : L"BUTTONS", x, y+288*s, 20*s, gold, 0, width, true);
        static constexpr const wchar_t* buttons[] = {L"A",L"B",L"X",L"Y",L"LB",L"RB",L"LT",L"RT",L"Back",L"Start",L"LS",L"RS"};
        const float gap = 7*s, step = (width+gap)/12;
        for (int i=0;i<12;++i) {
            const bool down = value[48+i] != 0;
            const float left=x+i*step, end=left+step-gap;
            g.Rect(left, y+326*s, end, y+389*s, down ? 0xff316049u : 0xff212328u);
            g.Text(buttons[i], (left+end)*0.5f, y+342*s, 24*s, down ? 0xffffffffu : present[48+i] ? text : dim, 1, end-left-4*s, down);
            if (i==1 && holding) g.Rect(left, y+385*s, left+(end-left)*(std::min)(1.f,float(now-holdStart)/kBackHold), y+389*s, good);
        }
        // Extra buttons, if the native layout has any.
        const float unit = width/20;
        for (int i=12;i<32;++i) if (value[48+i]) {
            const float left=x+(i-12)*unit;
            g.Rect(left,y+396*s,left+unit-gap,y+431*s,0xff316049u);
            g.Text(std::to_wstring(i+1),left+(unit-gap)*0.5f,y+400*s,20*s,good,1);
        }
        g.Text(ru ? L"\u041d\u0410\u0417\u041d\u0410\u0427\u0415\u041d\u041d\u042b\u0415 \u0414\u0415\u0419\u0421\u0422\u0412\u0418\u042f" : L"MAPPED ACTIONS", x, y+463*s, 20*s, gold, 0, width*0.4f, true);
        if (conflict) g.Text(ru ? L"\u041e\u0434\u043d\u043e \u043d\u0430\u0436\u0430\u0442\u0438\u0435 \u0432\u044b\u0437\u044b\u0432\u0430\u0435\u0442 \u043d\u0435\u0441\u043a\u043e\u043b\u044c\u043a\u043e \u0434\u0435\u0439\u0441\u0442\u0432\u0438\u0439" : L"One input triggers multiple actions",right,y+459*s,22*s,warn,2,width*0.59f);
        int n = 0;
        const auto entry = [&](const Text2& title) {
            if (n < 6) g.Text(ru ? title.ru : title.en, x + (n%2)*(half+56*s), y+(506+41*(n/2))*s,25*s,text,0,half);
            ++n;
        };
        for (int a : kMenuOrder) if (action[a]) entry(kActionName[a]);
        for (int m=0;m<kModActions;++m) if (action[kActions+m]) entry(kModName[m]);
        if (!n) g.Text(active ? (ru ? L"\u041d\u0435\u0442 \u043d\u0430\u0437\u043d\u0430\u0447\u0435\u043d\u0438\u044f" : L"No action assigned") : L"\u2014", x, y+506*s, 25*s, active ? warn : dim);
        if (n>6) g.Text(L"+ "+std::to_wstring(n-6),right,y+620*s,20*s,dim,2);
        if (backup) g.Text(ru ? L"\u0412\u0440\u0435\u043c\u0435\u043d\u043d\u044b\u0439 \u0432\u0432\u043e\u0434 XInput. \u041f\u043e\u0432\u0442\u043e\u0440\u0438\u0442\u0435 \u0432\u043e\u0441\u0441\u0442\u0430\u043d\u043e\u0432\u043b\u0435\u043d\u0438\u0435, \u0447\u0442\u043e\u0431\u044b \u0432\u0435\u0440\u043d\u0443\u0442\u044c\u0441\u044f \u043a \u043e\u0431\u044b\u0447\u043d\u043e\u043c\u0443 \u0432\u0432\u043e\u0434\u0443." :
            L"Temporary XInput. Select Restore gamepad again to return to native input.", x,y+649*s,21*s,gold,0,width);
        else if (devices>1) g.Text(ru ? L"\u0418\u0433\u0440\u0430 \u0447\u0438\u0442\u0430\u0435\u0442 \u043f\u0435\u0440\u0432\u044b\u0439 \u0433\u0435\u0439\u043c\u043f\u0430\u0434. \u041f\u0440\u043e\u0432\u0435\u0440\u044c\u0442\u0435, \u043e\u0442\u0432\u0435\u0447\u0430\u0435\u0442 \u043b\u0438 \u0432\u044b\u0431\u0440\u0430\u043d\u043d\u043e\u0435 \u0443\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432\u043e." :
            L"The game reads the first gamepad. Check that your device responds.", x,y+649*s,21*s,gold,0,width);
    }
};
