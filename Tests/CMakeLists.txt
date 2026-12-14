add_executable(CameraManagerTests
	CameraManagerTests.cpp
	${CMAKE_SOURCE_DIR}/Source/private/ecsControl.cpp
	${CMAKE_SOURCE_DIR}/../../Engine/Editor/private/EditorECS/ecsEditor.cpp
)
target_include_directories(CameraManagerTests PRIVATE
	${CMAKE_SOURCE_DIR}/Source/public
	${CMAKE_SOURCE_DIR}/../../Engine/Editor/public
)
target_link_libraries(CameraManagerTests PRIVATE Core Math EntitySystem RenderCore RenderEngine)
target_precompile_headers(CameraManagerTests PRIVATE
	<cassert> <cmath> <cstdint> <type_traits> <memory> <functional>
	<unordered_map> <vector> <string> <filesystem> <bitset>
	<thread> <mutex> <semaphore> <limits> <queue>
)
target_compile_definitions(CameraManagerTests PRIVATE CAMERA_SAMPLE_ROOT="${CMAKE_SOURCE_DIR}")
add_test(NAME CameraCoreTests COMMAND CameraManagerTests core)
add_test(NAME CameraGameControlTests COMMAND CameraManagerTests game)
add_test(NAME CameraEditorControlTests COMMAND CameraManagerTests editor)
