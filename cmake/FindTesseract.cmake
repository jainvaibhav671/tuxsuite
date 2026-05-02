find_path(TESSERACT_INCLUDE_DIR NAMES tesseract/baseapi.h)
find_library(TESSERACT_LIBRARY NAMES tesseract)
find_package_handle_standard_args(Tesseract
    REQUIRED_VARS TESSERACT_LIBRARY TESSERACT_INCLUDE_DIR)

if(Tesseract_FOUND AND NOT TARGET Tesseract::Tesseract)
    add_library(Tesseract::Tesseract UNKNOWN IMPORTED)
    set_target_properties(Tesseract::Tesseract PROPERTIES
        IMPORTED_LOCATION "${TESSERACT_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${TESSERACT_INCLUDE_DIR}")
endif()
