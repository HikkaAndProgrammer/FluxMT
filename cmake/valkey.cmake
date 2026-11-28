include(FetchContent)

macro(fluxmt_provide_valkey)
	if(NOT TARGET valkey::valkey)
		set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
		set(DISABLE_TESTS ON)
		set(ENABLE_EXAMPLES OFF)
		set(BUILD_SHARED_LIBS ${FLUXMT_SHARED_LIBS})

		FetchContent_Declare(valkey
			GIT_REPOSITORY "https://github.com/valkey-io/libvalkey.git"
			GIT_TAG "${FLUXMT_VALKEY_TAG}"
			GIT_SHALLOW TRUE
			SYSTEM
		)
		FetchContent_MakeAvailable(valkey)

		target_include_directories(valkey INTERFACE
			"$<BUILD_INTERFACE:${valkey_SOURCE_DIR}/include>"
		)
	endif()
endmacro()
