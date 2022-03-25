set(TARGETNAME resource)

include(CMakeRC.cmake)
cmrc_add_resource_library(
        resource_ini
        NAMESPACE
        ini
        WHENCE
        ini
        PREFIX
        ini
        "ini/config.ini"
)


