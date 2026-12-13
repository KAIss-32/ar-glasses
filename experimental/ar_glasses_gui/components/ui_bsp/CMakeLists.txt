idf_component_register(SRCS 
    "generated/gui_guider.c"
    "generated/setup_scr_screen.c"
    "generated/widgets_init.c"
    "generated/events_init.c"
    "custom/custom.c"
    "generated/images/_RGB_R_alpha_240x240.c"
    "generated/images/_RGB_G_alpha_240x240.c"
    "generated/images/_RGB_B_alpha_240x240.c"
    "generated/guider_fonts/lv_font_montserratMedium_16.c"
    INCLUDE_DIRS 
    "."
    "generated"
    "generated/images"
    "generated/guider_fonts"
    "custom"
    PRIV_REQUIRES lvgl
)