set(src_dirs
			AUDIO_I2S
			PLAYER
			RECORDER
			WAV
            LED)

set(include_dirs
			AUDIO_I2S
			PLAYER
			RECORDER
			WAV
            LED)

set(requires
            driver)

idf_component_register(SRC_DIRS ${src_dirs} INCLUDE_DIRS ${include_dirs} REQUIRES ${requires})

component_compile_options(-ffast-math -O3 -Wno-error=format -Wno-format)