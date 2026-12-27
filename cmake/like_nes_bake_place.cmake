function(like_nes_bake_assetc caller out_var)
  if(NOT LIKE_NES_ASSETC)
    message(FATAL_ERROR "${caller}: a mobile SDK bakes with the desktop SDK's assetc; "
                        "pass -DLIKE_NES_HOST_PREFIX=<desktop like-nes prefix>")
  endif()
  if(NOT EXISTS "${LIKE_NES_ASSETC}")
    message(FATAL_ERROR "${caller}: SDK prefix has no ${LIKE_NES_ASSETC}")
  endif()
  set(${out_var} "${LIKE_NES_ASSETC}" PARENT_SCOPE)
endfunction()

function(like_nes_bake_source caller what file out_var)
  get_filename_component(path "${file}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  if(NOT EXISTS "${path}" OR IS_DIRECTORY "${path}")
    message(FATAL_ERROR "${caller}: ${what} not found: ${path}")
  endif()
  set(${out_var} "${path}" PARENT_SCOPE)
endfunction()

function(like_nes_bake_claim caller target out out_var)
  if(out MATCHES "[/\\]")
    message(FATAL_ERROR "${caller}: OUT '${out}' must be a file name; it lands next to the executable")
  endif()
  if(NOT EXISTS "${LIKE_NES_LIBRARY_BUNDLE}")
    message(FATAL_ERROR "${caller}: SDK prefix has no ${LIKE_NES_LIBRARY_BUNDLE}")
  endif()

  # Имена сравниваются без учёта ASCII-регистра для переносимости между файловыми системами.
  # Hex keys не зависят от допустимых символов имени CMake-цели или разделителей list().
  string(TOLOWER "${out}" out_folded)
  string(SHA256 out_key "${out_folded}")
  string(SHA256 dep_key "${out_folded}.d")
  get_target_property(path_keys ${target} LIKE_NES_BAKE_PATH_KEYS)
  if(out_folded STREQUAL "library.bundle" OR out_key IN_LIST path_keys OR dep_key IN_LIST path_keys)
    message(FATAL_ERROR "${caller}: OUT '${out}' collides with a bundle or depfile for ${target}")
  endif()
  set_property(TARGET ${target} APPEND PROPERTY LIKE_NES_BAKE_PATH_KEYS "${out_key}" "${dep_key}")

  # Свой подкаталог, а не каталог exe: у одноконфигурационного генератора они совпали бы, копия
  # ниже стала бы копией файла в себя, и гейт SDK на Ninja не судил бы шаг, без которого у Visual
  # Studio и Xcode бандла рядом с exe нет. Подкаталог цели — чтобы игра и, скажем, её редактор с
  # одним OUT в одном каталоге не дали два правила на один выход.
  set(bake_dir "${CMAKE_CURRENT_BINARY_DIR}/like_nes_bake/${target}")
  file(MAKE_DIRECTORY "${bake_dir}")
  set(${out_var} "${bake_dir}/${out}" PARENT_SCOPE)
endfunction()

function(like_nes_bake_place caller target bundle)
  # В мобильном приложении бандлы едут в `assets/` `.app` или APK, а не рядом с exe.
  if(CMAKE_SYSTEM_NAME MATCHES "^(iOS|Android)$")
    like_nes_mobile_assets(${target} "${bundle}" "${LIKE_NES_LIBRARY_BUNDLE}")
    return()
  endif()
  # Копия — отдельной всегда исполняемой целью, а не POST_BUILD: тот идёт только при перелинковке
  # exe, и перепечённый после правки PNG бандл не доехал бы до каталога exe.
  get_target_property(placed ${target} LIKE_NES_BAKE_PLACED)
  if(NOT placed)
    if(TARGET ${target}_bundle)
      message(FATAL_ERROR "${caller}: target '${target}_bundle' is already defined")
    endif()
    add_custom_target(${target}_bundle
      COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:${target}>"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${LIKE_NES_LIBRARY_BUNDLE}"
              "$<TARGET_FILE_DIR:${target}>/library.bundle"
      VERBATIM)
    add_dependencies(${target} ${target}_bundle)
    set_property(TARGET ${target} PROPERTY LIKE_NES_BAKE_PLACED ON)
  endif()
  get_filename_component(name "${bundle}" NAME)
  string(TOLOWER "${name}" name_folded)
  string(SHA256 key "${name_folded}")
  set(copy_target "${target}_bundle_${key}")
  add_custom_target(${copy_target}
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:${target}>"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${bundle}" "$<TARGET_FILE_DIR:${target}>/${name}"
    DEPENDS "${bundle}"
    VERBATIM)
  add_dependencies(${target}_bundle ${copy_target})
endfunction()
