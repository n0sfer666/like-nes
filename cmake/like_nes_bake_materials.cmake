cmake_policy(SET CMP0116 NEW)
include("${CMAKE_CURRENT_LIST_DIR}/like_nes_bake_place.cmake")

function(like_nes_bake_materials target)
  set(caller like_nes_bake_materials)
  cmake_parse_arguments(PARSE_ARGV 1 _lnm "" "MATERIALS;EFFECTS;OUT;TEXTURES" "")
  if(NOT TARGET ${target})
    message(FATAL_ERROR "${caller}: '${target}' is not a target")
  endif()
  if(_lnm_UNPARSED_ARGUMENTS OR NOT _lnm_MATERIALS OR NOT _lnm_EFFECTS OR NOT _lnm_OUT)
    message(FATAL_ERROR "${caller}: usage ${caller}(<target> MATERIALS <file.mat> EFFECTS <file.wgsl> "
                        "OUT <bundle> [TEXTURES <manifest>])")
  endif()
  if("TEXTURES" IN_LIST ARGN AND NOT _lnm_TEXTURES)
    message(FATAL_ERROR "${caller}: TEXTURES needs a manifest, got '${_lnm_TEXTURES}'")
  endif()
  like_nes_bake_source(${caller} MATERIALS "${_lnm_MATERIALS}" materials)
  like_nes_bake_source(${caller} EFFECTS "${_lnm_EFFECTS}" effects)
  set(sources "${materials}" "${effects}")
  set(options "")
  if(_lnm_TEXTURES)
    like_nes_bake_source(${caller} TEXTURES "${_lnm_TEXTURES}" textures)
    list(APPEND sources "${textures}")
    set(options --textures "${textures}")
  endif()
  like_nes_bake_assetc(${caller} assetc)
  like_nes_bake_claim(${caller} ${target} "${_lnm_OUT}" bundle)
  add_custom_command(OUTPUT "${bundle}"
    COMMAND "${assetc}" --materials "${materials}" "${effects}" "${bundle}" ${options} --depfile "${bundle}.d"
    DEPENDS ${sources} "${assetc}"
    DEPFILE "${bundle}.d"
    COMMENT "Baking ${_lnm_OUT} from ${_lnm_MATERIALS}"
    VERBATIM)
  like_nes_bake_place(${caller} ${target} "${bundle}")
endfunction()
