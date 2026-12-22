gz_get_sources(tests)

gz_build_tests(TYPE PERFORMANCE
               SOURCES ${tests}
               ENVIRONMENT
                 GZ_GUI_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
                 GZ_IP=127.0.0.1)
