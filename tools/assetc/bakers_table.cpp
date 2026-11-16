#include "bakers.hpp"

#include <algorithm>

#include "light_bake.hpp"
#include "material_bake.hpp"
#include "platform_fs.hpp"

namespace asset::bakers {

bool materials(const std::string& src, const std::string& wgsl_src,
               std::vector<AssetInput>& out) {
    std::vector<uint8_t> table;
    mat::BakeError err;
    if (!mat::bake_materials_file(src, table, err)) {
        report("materials", src, err.line, err.message);
        return false;
    }
    push_table("materials", std::move(table), out);

    // Текст модуля едет ТЕМ ЖЕ бандлом, отдельным ассетом. Иначе рантайм искал бы исходник рядом с
    // exe: у таблицы материалов есть имена точек входа и нет модуля, в котором их искать, а
    // библиотека, чей шейдер лежит вне бандла, работает ровно до первой установленной сборки.
    std::vector<uint8_t> wgsl;
    if (!platform::read_bytes(wgsl_src, wgsl) || wgsl.empty()) {
        report("materials", wgsl_src, 0, "shader module unreadable");
        return false;
    }
    // CRLF сворачивается в LF: байты бандла обязаны быть функцией СОДЕРЖИМОГО, а не настройки
    // клона. `core.autocrlf=true` на Windows-раннере даёт по лишнему байту на строку, и сверка
    // `library.bundle` краснела там на 6192 против 6080, не говоря ни слова про сами материалы
    // (прогон 192ed67). `.gitattributes` закрывает это для нашего дерева, но артефакт не должен
    // зависеть и от чужого. WGSL от сворачивания не меняется.
    wgsl.erase(std::remove(wgsl.begin(), wgsl.end(), static_cast<uint8_t>('\r')), wgsl.end());
    wgsl.push_back(0);   // модуль уезжает в wgpu строкой: терминатор кладёт пекарь, а не читатель
    push_table("effects.wgsl", std::move(wgsl), out);
    return true;
}

// Светы (спека #18, вертикаль 3) — тот же чистый парсер, что у материалов, и по той же причине в
// том же бандле: их потребитель — golden-харнесс рендера, а не игра-образец. Секция отдельная от
// `materials`: у света своя ABI и свой читатель, а слитые в одну таблицу они заставляли бы
// перепекать библиотеку эффектов ради передвинутого источника.
bool lights(const std::string& src, std::vector<AssetInput>& out) {
    std::vector<uint8_t> table;
    light::BakeError err;
    if (!light::bake_lights_file(src, table, err)) {
        report("lights", src, err.line, err.message);
        return false;
    }
    push_table("lights", std::move(table), out);
    return true;
}

} // namespace asset::bakers
