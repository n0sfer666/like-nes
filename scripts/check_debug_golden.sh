#!/usr/bin/env bash
# Голден физики совпадает в Debug и в Release — инвариант 1 спеки #15, отдельным файлом.
#
# Отделён от `check_goldens.sh` по границе смысла, а не ради счётчика строк: остальные две проверки
# читают продукты ЧУЖИХ сборок (`build-ci`, `build-full`), а эта конфигурирует и собирает свой
# каталог под -O0 и держит собственный список целей. Список этот вдобавок связан маркером с шагом
# CI, и адрес эталона обязан указывать на файл, где список живёт, а не на файл, который его когда-то
# содержал.
#
# Зовётся напрямую (`bash scripts/check_debug_golden.sh`) и через `check_goldens.sh debug` — имя
# упавшей проверки от этого не меняется.
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 1

# Список — только цели, лежащие на пути СОСТОЯНИЯ: дерево Debug'ом собирать незачем. Таблица синуса
# в нём потому, что вращение считается ею, и её собственное расхождение между уровнями оптимизации
# обязано быть названо ею, а не голденом сцены.
#
# `framework_physics_perf_test` в списке потому, что его эталон счётчиков — такой же голден: он
# сверяет ЧИСЛО работы, а не хеш состояния. Отдельного литерала ему не нужно — эталон внутри
# бинаря, и Debug валится тем же сравнением, что Release. Этап от него дороже секунд на тридцать:
# сцена кучи на -O0 стоит порядка 28 мс на кадр против 2.3 на -O3.
#
STATE_TARGETS="framework_physics_test framework_physics_point_test framework_physics_sat_test framework_physics_gap_test framework_physics_order_test framework_physics_range_test framework_physics_clamp_test framework_physics_terms_test framework_physics_rt_test framework_physics_perf_test framework_physics_query_test framework_physics_corner_test framework_tilemap_test framework_tilemap_seam_test framework_physics_overlap_test framework_physics_index_test framework_physics_filter_test framework_physics_event_test framework_physics_stack_test framework_physics_impact_test framework_physics_sleep_test framework_physics_band_test framework_physics_wake_test framework_physics_handle_test framework_physics_depth_test framework_physics_snapshot_test framework_physics_snapshot_islands_test framework_ids_test framework_rollback_plan_test framework_rollback_test framework_replay_test framework_depth_floor_test framework_depth_move_test framework_hits_box_test framework_hits_struck_test framework_hits_hitstop_test framework_kinematic_path_test framework_kinematic_movers_test framework_graphics_autoscroll_test framework_character_core_test framework_scene_classes_test framework_scene_load_test framework_graphics_zone_test framework_viewport_settings_test assetc_viewport_test framework_flick_test framework_action_buffer_test framework_physics_pendulum_test framework_trig_test framework_tilemap_bake_test framework_tilemap_refusal_test framework_tilemap_slope_test framework_tilemap_oneway_test framework_tilemap_ladder_test framework_graphics_clip_test framework_graphics_event_test framework_graphics_anim_test framework_graphics_path_test framework_graphics_atlas_test framework_graphics_atlas_refusal_test framework_graphics_debug_test framework_graphics_batch_test framework_graphics_tile_test framework_graphics_particle_test framework_graphics_viewport_test"

# Расхождение между уровнями оптимизации в целочисленной арифметике — это UB, а не «погрешность»,
# и локально оно проверяемо целиком: ни раннера, ни железа тут не нужно.
GOLDENS=()
golden() { GOLDENS+=("$1|$2|$3"); }
# Тот же литерал, что у Release-шага в CI. Сверять Debug сам с собой значило бы проверять, что
# -O0 воспроизводим, а не что он согласен с -O3, — то есть не проверять ничего.
golden framework_physics_test "physics-state-hash = 0xf238d0bc34325db6" "физики"
# Четвёртый — свёртка ответов запросов к тайловой сетке: доли и точки считаются той же
# арифметикой fix32, и расхождение уровней оптимизации на них тоже было бы UB.
golden framework_tilemap_test "tilemap answers hash = 0xb19419157787b1c3" "ответов тайлмапа"
# Пятый — байты испечённой таблицы карт: собираются они тем же разбором числа по int64, что и
# таблица профиля выше, и по тому же основанию обязаны совпасть между -O0 и -O3.
golden framework_tilemap_bake_test "hash 0xcd034f07f57b5f8b" "таблицы карт"
# Седьмой — анимационное состояние (гейт 1 спеки #17). Шкала клипа берётся делением с остатком
# по uint64, а перескок кадров при скорости выше единицы — разностью порядковых номеров шага:
# расхождение уровней оптимизации здесь было бы UB, а не «другой кадр».
golden framework_graphics_anim_test "anim-state hash = 0x8db6e6730e0c446f" "анимационного состояния"
# Восьмой и девятый — траектория камеры (гейт 5 спеки #17). Каналов два, и оба здесь: потолок
# скорости считает длину целочисленным корнем, привязка к пикселю делит с ОКРУГЛЕНИЕМ ВНИЗ по
# int64, тряска умножает амплитуду на затухание тем же int64. Центр состояния не знает про две
# последние вовсе — одним каналом расхождение -O0 с -O3 в них прошло бы молча.
golden framework_graphics_path_test "camera-path hash = 0x15028037bdca9f22" "траектории камеры"
# Десятый — байты нарезки атласа (шаг D спеки #17): привязка разбирается из десятичной записи
# в Q16.16 умножением и делением по int64, то есть тем же местом, что таблицы профиля и карт.
golden framework_graphics_atlas_test "hash 0xa9b9b74a0152af52" "нарезки атласа"
golden framework_graphics_path_test "camera-view hash = 0xd6c2f15de2ab50f8" "вида камеры"
# Одиннадцатый — поток квадов отладочного оверлея (шаг E спеки #17): половина стороны берётся
# умножением на 1/2 в Q16.16, ширина глифа — дробью 9/25 от кегля, курсор текста копит шаг
# сложением. Все три — арифметика по int64, то есть то же основание, что у десяти выше.
golden framework_graphics_debug_test "debug-overlay hash = 0x922ccf9cf4b0aecc" "отладочного оверлея"
# Двенадцатый — порядок отрисовки и батчи (вертикаль 2, шаг A): ключ сортировки собран сдвигами
# по int64, полуразмеры 9-slice — умножением на 1/2 в Q16.16. То же основание, что у одиннадцати
# выше.
golden framework_graphics_batch_test "sprite-batch hash = 0xbda7b692a87b1155" "порядка отрисовки"
# Двенадцатый — поток спрайтов тайловой карты (вертикаль 2, шаг B). Окно считается
# целочисленным делением с округлением ВНИЗ по сырому Q16.16 со знаком, а центр и полуразмер
# тайла — умножением на 1/2: расхождение -O0 с -O3 здесь было бы UB, а не «сдвинулась картинка».
golden framework_graphics_tile_test "tile-draw hash = 0x599044fa7aabfddc" "отрисовки тайлов"
# Тринадцатый — состояние эмиттеров частиц (гейт 4 спеки #17): направление через табличный
# `sin_turns`/`cos_turns` по Q16.16, затухание умножением на дробь, доля темпа — сложением.
golden framework_graphics_particle_test "particle-sim hash = 0xab81c90241aaa65a" "частиц"
# Четырнадцатый — развёртка зума (вертикаль 2, шаг D): половина видимой области считается
# делением в Q16.16, привязка к пикселю — делением с округлением ВНИЗ по int64 со знаком.
golden framework_graphics_zone_test "zone 640x360 coverage hash = 0xfa700b97d63153f4" "покрытия зоны 640x360"
golden framework_graphics_viewport_test "viewport hash = 0x5bcea5ecad651b07" "зума"

debug_golden() {
    cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
        -DAUDIO_MINIAUDIO=OFF -DPLUGIN_UI=OFF -DPLUGIN_WASM=OFF >/dev/null || return 1
    BUILD_DIR=build-debug LIKE_NES_BUILD_SUBSET=1 LIKE_NES_BUILD_TYPE=Debug \
        LIKE_NES_BUILD_TARGETS="$STATE_TARGETS" bash scripts/build_check.sh || return 1
    local t bin out row target lit label got rc=0
    for row in "${GOLDENS[@]}"; do
        target=${row%%|*}
        case " $STATE_TARGETS " in
        *" $target "*) ;;
        *) echo "голден цели $target не сверяется: её нет в STATE_TARGETS"; rc=1 ;;
        esac
    done
    for t in $STATE_TARGETS; do
        bin=$(find build-debug -maxdepth 2 -type f \( -name "$t" -o -name "$t.exe" \) | head -1)
        if [ -z "$bin" ]; then echo "$t не собран"; rc=1; fi
        out=""
        if [ -n "$bin" ]; then
            out=$("$bin") || rc=1
            printf '%s\n' "$out" | grep -q ": PASS" || { printf '%s\n' "$out"; rc=1; }
        fi
        for row in "${GOLDENS[@]}"; do
            IFS='|' read -r target lit label <<<"$row"
            [ "$target" = "$t" ] || continue
            got=$(printf '%s\n' "$out" | grep -o "${lit%0x*}0x[0-9a-f]*")
            if [ "$got" != "$lit" ]; then
                echo "Debug разошёлся с Release по голдену $label: '$got'"
                rc=1
            fi
        done
    done
    return $rc
}

debug_golden
exit $?
