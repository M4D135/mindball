cmake_minimum_required(VERSION 3.24)
project(RicocheyFerroWindows LANGUAGES CXX RC)
if(NOT WIN32)
    message(FATAL_ERROR "Utiliser construire.sh pour la compilation croisée depuis macOS/Linux.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
get_filename_component(FERRO ".." ABSOLUTE)
set(UE "${FERRO}/../unreal")
set(PRIVE "${UE}/Source/Ricochey/Private")
set(GEN "${CMAKE_CURRENT_BINARY_DIR}/gen")
file(MAKE_DIRECTORY "${GEN}")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${FERRO}/niveaux.py" "${GEN}" COMMAND_ERROR_IS_FATAL ANY)
add_executable(Ricochey WIN32 Fenetre.cpp Sortie.cpp Ricochey.rc
    "${FERRO}/Simulation.cpp" "${FERRO}/Niveaux.cpp" "${FERRO}/Partie.cpp"
    "${FERRO}/Portes.cpp" "${FERRO}/Son.cpp" "${PRIVE}/RicocheyAutoPilotBrain.cpp")
set_property(SOURCE Ricochey.rc APPEND PROPERTY OBJECT_DEPENDS "${FERRO}/ressources/Ricochey.ico")
target_include_directories(Ricochey PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${FERRO}" "${GEN}" "${UE}/Source/Ricochey/Public")
target_link_libraries(Ricochey PRIVATE d3d11 d3dcompiler dxgi winmm shell32 uuid)
if(MSVC)
    target_compile_options(Ricochey PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8> $<$<COMPILE_LANGUAGE:CXX>:/fp:strict> $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
    set_property(TARGET Ricochey PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
elseif(MINGW)
    target_compile_options(Ricochey PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-ffp-contract=off>)
    target_link_options(Ricochey PRIVATE -municode -static)
endif()
add_custom_command(TARGET Ricochey POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Ricochey>/Ressources"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/Jeu.hlsl" "$<TARGET_FILE_DIR:Ricochey>/Ressources/"
    COMMAND "${Python3_EXECUTABLE}" "${FERRO}/moteur/maillages.py"
        "${UE}/SourceAssets/RicocheyKit/Generated" "$<TARGET_FILE_DIR:Ricochey>/Ressources/Maillages"
    VERBATIM)
enable_testing()
add_test(NAME rendu_direct3d_warp COMMAND Ricochey --essai --warp --journal "${CMAKE_CURRENT_BINARY_DIR}/Ricochey-WARP.txt")
set_tests_properties(rendu_direct3d_warp PROPERTIES TIMEOUT 90)
