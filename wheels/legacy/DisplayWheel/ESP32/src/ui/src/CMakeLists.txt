SET(SOURCES ui_BootScreens.c
    ui_MainScreen.c
    ui_FormulaScreen.c
    ui.c
    ui_comp_hook.c
    ui_helpers.c
    ui_img_logo_800480_png.c
    fonts/ui_font_MR100.c
    fonts/ui_font_MR120.c
    fonts/ui_font_MR160.c
    fonts/ui_font_MR180.c
    fonts/ui_font_MR70.c
    fonts/ui_font_MR80.c
    fonts/ui_font_MR90.c)

add_library(ui ${SOURCES})
