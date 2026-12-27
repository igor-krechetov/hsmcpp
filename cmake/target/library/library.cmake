message("Deploy Target: Library")

set(CMAKE_INSTALL_INCLUDEDIR "include/hsmcpp")
set(CMAKE_INSTALL_LIBDIR "lib")

set (DEPLOY_DIR ${CMAKE_INSTALL_INCLUDEDIR})
set (DEPLOY_FILES ${LIBRARY_HEADERS}
                  ${FILES_SCXML2GEN})

foreach(ITEM ${LIBRARY_HEADERS})
    get_filename_component(ITEM_PATH ${ITEM} DIRECTORY)
    get_filename_component(ITEM_NAME ${ITEM} NAME)
    file(RELATIVE_PATH ITEM_PATH_RELATIVE "${HSM_INCLUDES_ROOT}" "${ITEM_PATH}")
    # Headers outside of the include tree (e.g. the generated version.hpp) go to the root. On Windows
    # file(RELATIVE_PATH) returns an absolute path when the paths are on different drives.
    if (ITEM_PATH_RELATIVE MATCHES "^\\.\\." OR IS_ABSOLUTE "${ITEM_PATH_RELATIVE}")
        set(ITEM_PATH_RELATIVE "")
    endif()

    install(FILES ${ITEM} DESTINATION ${DEPLOY_DIR}/${ITEM_PATH_RELATIVE})
endforeach()


# Generate cmake version file
include(CMakePackageConfigHelpers)

write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/hsmcpp-configVersion.cmake
                                 VERSION ${PROJECT_VERSION}
                                 COMPATIBILITY SameMajorVersion )
configure_file(./pkgconfig/hsmcpp.pc.in hsmcpp.pc @ONLY)
install(FILES "${PROJECT_BINARY_DIR}/hsmcpp.pc" DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
install(TARGETS ${HSM_LIBRARY_NAME} DESTINATION ${CMAKE_INSTALL_LIBDIR})

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/pkgconfig/cmake/hsmcpp-config.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${HSM_LIBRARY_NAME}/)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/hsmcpp-configVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${HSM_LIBRARY_NAME}/ )
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/tools/scxml2gen/CMakeLists.txt
                ${FILES_SCXML2GEN}
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${HSM_LIBRARY_NAME}/scxml2gen)

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/install.cmake)
