# CMakeLists.txt for AMOLED

if(NOT TARGET xr)
  message(FATAL_ERROR
          "AMOLED expects the libxr target 'xr' to exist before this module is included")
endif()

# Header-only module; implementation lives in AMOLED.hpp / xrobot_main.hpp.
target_include_directories(xr PUBLIC ${CMAKE_CURRENT_LIST_DIR})

# INTERFACE deps shell
get_filename_component(_MODULE_DIRNAME ${CMAKE_CURRENT_LIST_DIR} NAME)
set(_DEPS_TARGET "${_MODULE_DIRNAME}_deps")
add_library(${_DEPS_TARGET} INTERFACE)
target_compile_features(${_DEPS_TARGET} INTERFACE cxx_std_17)

# find_package(YourPkg REQUIRED COMPONENTS a b c)

# target_link_libraries(${_DEPS_TARGET} INTERFACE
#   # YourLibA
#   # YourLibB
# )

foreach(_dep IN ITEMS idf::esp_lcd idf::esp_driver_spi idf::esp_driver_gpio)
  if(TARGET ${_dep})
    target_link_libraries(${_DEPS_TARGET} INTERFACE ${_dep})
  endif()
endforeach()

foreach(_managed_dep IN ITEMS idf::esp_lcd_co5300 idf::espressif__esp_lcd_co5300)
  if(TARGET ${_managed_dep})
    target_link_libraries(${_DEPS_TARGET} INTERFACE ${_managed_dep})
  endif()
endforeach()

# target_compile_definitions(${_DEPS_TARGET} INTERFACE
#   # FOO=1
# )
# target_compile_options(${_DEPS_TARGET} INTERFACE
#   # -Wall
# )

# Register to global
set_property(GLOBAL APPEND PROPERTY XR_MODULE_DEPS ${_DEPS_TARGET})
