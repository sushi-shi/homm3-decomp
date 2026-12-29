// Called on the open adventure map after the last wide battle.
static void checkMapDrag()
{
    advManager& map = *gpAdvManager;
    if (!map.advWindow || gpWindowManager->TopWindow() != map.advWindow)
        fail("the adventure window did not return after combat");
    const type_point origin = map.map_origin;
    const int oldX = map.scrollX, oldY = map.scrollY;
    const int oldSetting = Era::settings().smoothMapScroll;
    Era::settings().smoothMapScroll = 1;
    Era::straightenMap();
    // Drag towards the middle of the map so the edge cannot limit this step.
    // 0                    25 26       32    37 pixels
    // |----- still a click ---|--------|-----|
    //                       dragging   tile  release
    const int sign = origin.x + advManager::HERO_VIEW_TILE_X < MAP_WIDTH / 2 ? -1 : 1;
    message press;
    memset(&press, 0, sizeof(press));
    press.id = MESSAGE_WIDGET;
    press.codeX = widget::WIDGET_RIGHT_SELECT;
    press.mouseX = 300;
    press.mouseY = 210;
    Era::dragMap(press);
    map.ProcessHover(press.mouseX + sign * 25, press.mouseY);
    if (Era::draggingMap() || map.scrollX || map.scrollY || map.map_origin != origin)
        fail("the map moved before the right-button drag threshold");
    map.ProcessHover(press.mouseX + sign * 26, press.mouseY);
    if (!Era::draggingMap() || map.scrollX != sign * 26 || map.scrollY || map.map_origin != origin)
        fail("a sub-tile drag did not move the visible adventure map");
    int firstX = 0, firstY = 0, nextX = 300, nextY = 210;
    Era::holdPointer(firstX, firstY);
    Era::holdPointer(nextX, nextY);
    if (firstX != nextX || firstY != nextY)
        fail("the pointer followed the mouse during a drag");

    message up = press;
    up.id = MESSAGE_RIGHT_BUTTON_UP;
    up.mouseX += sign * 37;
    Era::dragMap(up);
    if (Era::draggingMap() || map.map_origin != type_point(origin.x - sign, origin.y, origin.z) ||
        map.scrollX != sign * 5 || map.scrollY)
        fail("the release dropped the final tile or its five remaining pixels");
    Era::settings().smoothMapScroll = 0;
    Era::mapScrollingChanged();
    if (map.scrollX || map.scrollY || map.lastHoverX != INT_MIN || map.lastHoverY != INT_MIN)
        fail("disabling map dragging left pixel offsets or hover state");
    Era::dragMap(press);
    map.ProcessHover(up.mouseX, up.mouseY);
    if (Era::draggingMap() || map.scrollX || map.scrollY)
        fail("the disabled scroll option still moved the map");

    Era::settings().smoothMapScroll = oldSetting;
    Era::mapScrollingChanged();
    map.map_origin = origin;
    map.scrollX = oldX;
    map.scrollY = oldY;
    map.UpdateRadar(true, true, false, false, false);
    map.CompleteDraw(false);
    map.UpdateScreen();
}
