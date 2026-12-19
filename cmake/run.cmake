if(NOT EXISTS "${game_data_directory}/data")
    message(FATAL_ERROR "No game data in ${game_data_directory}, import it once with the setup target, for example:\n"
        "  cmake --build --preset dev --target setup")
endif()
if(NOT EXISTS "${game_data_directory}/help")
    message(FATAL_ERROR "No help in ${game_data_directory}, run the setup target again:\n"
        "  cmake --build --preset dev --target setup")
endif()
separate_arguments(extra_arguments NATIVE_COMMAND "${run_arguments} $ENV{NL2_RUN_ARGS}")
execute_process(
    COMMAND "${program}" --base "${game_data_directory}" --data "${source_directory}/assets/data" --data "${generated_data_directory}"
        --help "${game_data_directory}/help" ${extra_arguments}
    RESULT_VARIABLE run_result)
if(NOT run_result EQUAL 0)
    message(FATAL_ERROR "${program} ended with ${run_result}")
endif()
