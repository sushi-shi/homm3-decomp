// DL570. Supply the clicks in place of drawing ACM_Arts.txt. The real window
// driver looks up each description and shows it through the ordinary popup.
static bool clickArtifactSets(int kind, Era::WindowState&, Era::WindowDriver* driver)
{
    if (!driver || kind != Era::WindowKindArtifactSets)
        return false;
    Era::Window e = {0};
    static Era::WindowResult r;
    memset(&r, 0, sizeof(r));
    e.window = kind;
    e.action = Era::WindowActionRight;
    // DL570 rows 10 and 56. Both decorations are Def widgets numbered 25.
    e.item = Era::templateItemId(kind, 'D', 25, "classttl.def");
    Headless::silence();
    driver->answer(e, r);
    check(e.item == 501 && Headless::said.empty(), "The artifact table title has no Breastplate popup");
    const int breastplate = Era::templateItemId(kind, 'D', 25, "comartifact.def");
    check(breastplate == eArtifactBreastplateOfPetrifiedWood &&
          Era::templateItemId(Era::WindowKindBattlefield,'D',38,"frame.def")==48 &&
          Era::templateItemId(Era::WindowKindBattlefield,'B',38,"button.def")==38,
          "The Breastplate portrait and the battlefield Random button keep their numbers");
    const int items[] = {-1, 0, breastplate, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 500};
    for (unsigned i = 0; i < sizeof(items) / sizeof(items[0]); ++i) {
        Headless::silence();
        e.item = items[i];
        driver->answer(e, r);
        char label[80];
        sprintf(label, "Artifact table right click on item %d", e.item);
        if (e.item >= 0 && e.item <= 170)
            check(Headless::said.size() == 1 &&
                  Headless::said[0] == Era::expandNames(akArtifactTraits[e.item].m_description), label);
        else
            check(Headless::said.empty(), label);
    }
    Headless::silence();
    e.action = Era::WindowActionRelease;
    e.item = 161;
    driver->answer(e, r);
    check(Headless::said.empty(), "Releasing a class artifact does not show a description");
    e.item = 30722;
    driver->answer(e, r);
    return r.close == Era::WindowCloseAccept;
}

static void checkArtifactSets()
{
    bool (*show)(int, Era::WindowState&, Era::WindowDriver*) = Era::showWindow;
    Headless::replace(show, clickArtifactSets);
    check(Era::artifactSets(), "OK closes the artifact table after viewing class pieces");
}
