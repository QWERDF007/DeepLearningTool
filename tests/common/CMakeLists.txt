find_package(Qt6 REQUIRED COMPONENTS Core Gui Test)

dlt_add_test_executable(dltool_common_geometry_tests
    SOURCES test_GeometryKernel.cpp
    LINK_LIBRARIES
        Qt6::Core
        Qt6::Gui
        Qt6::Test
        dltool_common
    INCLUDE_DIRECTORIES
        ${CMAKE_SOURCE_DIR}/src/common/include
    LABELS "ordinary;common"
    ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:dltool_common>"
        "PATH=path_list_prepend:${OpenCV_BIN_DIR}"
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Gui>"
)

dlt_add_test_executable(dltool_common_async_operation_workflow_tests
    SOURCES test_AsyncOperationWorkflow.cpp
    LINK_LIBRARIES
        Qt6::Core
        Qt6::Test
        dltool_common
    INCLUDE_DIRECTORIES
        ${CMAKE_SOURCE_DIR}/src/common/include
    LABELS "ordinary;common"
    ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:dltool_common>"
        "PATH=path_list_prepend:${OpenCV_BIN_DIR}"
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
)

dlt_add_test_executable(dltool_common_json_tests
    SOURCES test_JsonUtils.cpp
    LINK_LIBRARIES Qt6::Core Qt6::Test dltool_common
    INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/src/common/include
    LABELS "ordinary;common"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
)

foreach(pair IN ITEMS "MaskRle:mask_rle" "WatershedRefiner:watershed_refiner")
    string(REPLACE ":" ";" parts "${pair}")
    list(GET parts 0 source)
    list(GET parts 1 suffix)
    dlt_add_test_executable(dltool_common_${suffix}_tests
        SOURCES test_${source}.cpp LINK_LIBRARIES Qt6::Test Qt6::Gui dltool_common
        INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/src/common/include
        LABELS "ordinary;common" ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:$<TARGET_FILE_DIR:dltool_common>" "PATH=path_list_prepend:${OpenCV_BIN_DIR}" "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endforeach()
