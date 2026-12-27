#include "Editor/resource.h"
#include "EditorResources/EditorPictures.h"

namespace editorresources {

const EditorProgram& mapEditorProgram()
{
    static const EditorProgram program = {
        "h3maped.exe",
        2134016,
        "4480fba145c9f885942cc668d4bce430fe39c0fa482d1a6e58f96318ab857a37",
        {
            { IDR_MAINFRAME, "bitmap128.bmp", 15 },
            { IDR_BRUSH_TOOLBAR, "bitmap137.bmp", 4 },
            { IDR_TERRAIN_TOOLBAR, "bitmap141.bmp", 10 },
            { IDR_ROAD_TOOLBAR, "bitmap148.bmp", 4 },
            { IDR_RIVER_TOOLBAR, "bitmap151.bmp", 5 },
            { IDR_MODE_BAR, "bitmap314.bmp", 20 },
            { IDR_OBSTACLE_BRUSH_TOOLBAR, "bitmap350.bmp", 16 },
            { IDR_OBSTACLE_TOOLBAR, "bitmap352.bmp", 1 },
        },
        {
            { IDB_SPLASH, "bitmap303.bmp" },
        },
        {
            { IDB_PANNER_BOTH, "bitmap216.bmp" },
            { IDB_PANNER_HORZ, "bitmap217.bmp" },
            { IDB_PANNER_VERT, "bitmap218.bmp" },
            { IDB_CHECK_MARK, "bitmap242.bmp" },
            { IDB_CHECK_MARK_SMALL, "bitmap309.bmp" },
        },
        {
            { IDC_PAN_BOTH, "cursor219.cur" },
            { IDC_PAN_HORZ, "cursor220.cur" },
            { IDC_PAN_VERT, "cursor221.cur" },
            { IDC_PAN_NORTH, "cursor222.cur" },
            { IDC_PAN_SOUTH, "cursor223.cur" },
            { IDC_PAN_EAST, "cursor224.cur" },
            { IDC_PAN_WEST, "cursor225.cur" },
            { IDC_PAN_NORTHEAST, "cursor226.cur" },
            { IDC_PAN_NORTHWEST, "cursor227.cur" },
            { IDC_PAN_SOUTHEAST, "cursor228.cur" },
            { IDC_PAN_SOUTHWEST, "cursor229.cur" },
            { IDC_OPEN_HAND, "cursor316.cur" },
            { IDC_CLOSED_HAND, "cursor317.cur" },
            { IDC_POINTING_HAND, "cursor318.cur" },
        },
        {
            { IDR_MAINFRAME, "MapEditor.ico" },
        },
    };
    return program;
}

}
