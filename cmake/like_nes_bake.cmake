# like_nes_bake(<цель> MANIFEST <файл> OUT <бандл> [TOOL <цель|путь>]) — бейк ассетов игры
# поставленным assetc (спека #24, В4) или инструментом игры с её видами записей (спека #29, В2а).
# Бандл печётся в `like_nes_bake/` каталога сборки, а рядом с exe его кладёт цель `<цель>_bundle`
# вместе с library.bundle движка; в мобильном приложении они едут в `assets/`.
# Одной цели можно назначить несколько манифестов, если их OUT и depfile не пересекаются.

# assetc пишет в depfile абсолютные пути, и их все генераторы читают одинаково; NEW — ради одного
# поведения у любой игры, а не того, что задал её cmake_minimum_required (у < 3.20 — OLD и
# предупреждение). Функции запоминают политики в момент определения, поэтому ставится здесь.
cmake_policy(SET CMP0116 NEW)
include("${CMAKE_CURRENT_LIST_DIR}/like_nes_bake_place.cmake")

function(like_nes_bake target)
  cmake_parse_arguments(PARSE_ARGV 1 _lnb "" "MANIFEST;OUT;TOOL" "")
  if(NOT TARGET ${target})
    message(FATAL_ERROR "like_nes_bake: '${target}' is not a target")
  endif()
  if(_lnb_UNPARSED_ARGUMENTS OR NOT _lnb_MANIFEST OR NOT _lnb_OUT)
    message(FATAL_ERROR "like_nes_bake: usage like_nes_bake(<target> MANIFEST <file> OUT <bundle> [TOOL <tool>])")
  endif()
  like_nes_bake_source(like_nes_bake MANIFEST "${_lnb_MANIFEST}" manifest)
  # Инструмент игры — цель этой же сборки или готовый бинарь хоста (мобильная сборка не может
  # запустить то, что собирает под телефон). Путь — абсолютный и существующий: относительный
  # разрешился бы от каталога сборки, и опечатка всплыла бы посреди сборки, а не здесь. Пустой
  # или NOTFOUND TOOL молча откатился бы на assetc SDK, и отказ вида пришёл бы со сборки. Ключ
  # ищется в ARGN: `TOOL ""` cmake_parse_arguments не кладёт в KEYWORDS_MISSING_VALUES ни при какой
  # CMP0174, а `if(NOT …)` ложен и для пустого, и для `*-NOTFOUND`.
  if("TOOL" IN_LIST ARGN AND NOT _lnb_TOOL)
    message(FATAL_ERROR "like_nes_bake: TOOL needs a target or an absolute path, got '${_lnb_TOOL}'")
  endif()
  if(_lnb_TOOL AND TARGET ${_lnb_TOOL})
    set(tool "$<TARGET_FILE:${_lnb_TOOL}>")
    set(tool_dep ${_lnb_TOOL})
  elseif(_lnb_TOOL)
    if(NOT IS_ABSOLUTE "${_lnb_TOOL}" OR NOT EXISTS "${_lnb_TOOL}" OR IS_DIRECTORY "${_lnb_TOOL}")
      message(FATAL_ERROR "like_nes_bake: TOOL '${_lnb_TOOL}' is neither a target nor an existing absolute path")
    endif()
    # Бинарь, собранный против префикса другой сборки, печёт бандл чужим ядром; штамп рядом с ним
    # пишет его проект — та же сверка _ln_build, что у assetc хост-префикса.
    if(NOT EXISTS "${_lnb_TOOL}.like-nes-build")
      message(FATAL_ERROR "like_nes_bake: TOOL '${_lnb_TOOL}' has no ${_lnb_TOOL}.like-nes-build stamp; "
                          "build it against the desktop prefix of the same tree")
    endif()
    file(STRINGS "${_lnb_TOOL}.like-nes-build" stamp LIMIT_COUNT 1)
    if(NOT "${stamp}" STREQUAL "${_ln_build}")
      message(FATAL_ERROR "like_nes_bake: TOOL '${_lnb_TOOL}' was built against like-nes build '${stamp}', "
                          "not ${_ln_build} of this SDK; rebuild it against the desktop prefix of the same tree")
    endif()
    set(tool "${_lnb_TOOL}")
    set(tool_dep "${_lnb_TOOL}")
  else()
    like_nes_bake_assetc(like_nes_bake tool)
    set(tool_dep "${tool}")
  endif()
  like_nes_bake_claim(like_nes_bake ${target} "${_lnb_OUT}" bundle)
  # PNG и прочие исходники приходят только через depfile: в DEPENDS их не перечислить, их знает
  # лишь манифест. Сам инструмент — в DEPENDS, иначе новый SDK не перепёк бы старый бандл.
  add_custom_command(OUTPUT "${bundle}"
    COMMAND "${tool}" --manifest "${manifest}" "${bundle}" --depfile "${bundle}.d" "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:--strict>"
    DEPENDS "${manifest}" ${tool_dep}
    COMMAND_EXPAND_LISTS
    DEPFILE "${bundle}.d"
    COMMENT "Baking ${_lnb_OUT} from ${_lnb_MANIFEST}"
    VERBATIM)
  like_nes_bake_place(like_nes_bake ${target} "${bundle}")
endfunction()
