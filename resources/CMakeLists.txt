# Resources

# Qt Resource file
qt6_add_resources(PicoLabResources
    ${CMAKE_CURRENT_SOURCE_DIR}/picolab.qrc
)

# Install resources
install(FILES
    icons/picolab.svg
    DESTINATION share/pixmaps
    RENAME picolab.svg
)

# Desktop entry
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/picolab.desktop.in
    ${CMAKE_CURRENT_BINARY_DIR}/picolab.desktop
    @ONLY
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/picolab.desktop
    DESTINATION share/applications
)

# MIME type
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/picolab.xml.in
    ${CMAKE_CURRENT_BINARY_DIR}/picolab.xml
    @ONLY
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/picolab.xml
    DESTINATION share/mime/packages
)