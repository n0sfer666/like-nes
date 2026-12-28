#include "platform_fs.hpp"

#include "platform_fs_internal.hpp"
#include "platform_path.hpp"

namespace platform {
namespace {

template <class Buffer>
bool read_opened(std::FILE* file, Buffer& out, size_t max_bytes) {
    if (!file) return false;
    out.clear();
    typename Buffer::value_type buffer[4096];
    bool ok = true;
    for (size_t n; ok && (n = std::fread(buffer, 1, sizeof(buffer), file)) > 0;) {
        if (n > max_bytes - out.size()) ok = false;
        else out.insert(out.end(), buffer, buffer + n);
    }
    ok = ok && std::ferror(file) == 0;
    std::fclose(file);
    if (!ok) out.clear();
    return ok;
}

std::FILE* open_bounded(const std::string& path) {
    if (path.empty() || path.find('\0') != path.npos) return nullptr;
    return detail::open_regular_read(path);
}

} // namespace

std::string parent_dir(const std::string& p) {
    if (p.empty()) return {};
    size_t slash = p.size();
    while (slash > 0 && !is_sep(p[slash - 1])) --slash;
    if (slash == 0) return root_len(p) ? p.substr(0, root_len(p)) : std::string(".");
    // Обрезать разделитель можно не всегда: у exe в корне (`C:\app.exe`, `/app`) отрезанный слэш
    // оставил бы `C:` — drive-relative путь, который разрешается от текущего каталога диска, — и
    // `exe_dir() + "/assets"` уехал бы мимо. В корне возвращаем сам корень.
    const size_t root = root_len(p);
    return slash <= root ? p.substr(0, root) : p.substr(0, slash - 1);
}
std::string exe_dir() { return parent_dir(exe_path()); }

bool read_text(const std::string& path, std::string& out) {
    return read_opened(open_file(path, "rb"), out, SIZE_MAX);
}

bool read_text(const std::string& path, std::string& out, size_t max_bytes) {
    return read_opened(open_bounded(path), out, max_bytes);
}

bool read_bytes_capped(const std::string& path, std::vector<uint8_t>& out, size_t max_bytes) {
    return read_opened(open_bounded(path), out, max_bytes);
}

// Keep the uncapped reader's existing stream semantics.
bool read_bytes(const std::string& path, std::vector<uint8_t>& out) {
    return read_opened(open_file(path, "rb"), out, SIZE_MAX);
}

bool ensure_dir(const std::string& path) {
    const size_t root = root_len(path);
    size_t end = path.size();
    while (end > root && is_sep(path[end - 1])) --end;
    for (size_t i = root; i < end; ++i) {
        // Пустой компонент (дубль разделителя) каталогом не является: на "C:\\dir" префикс до
        // второго слэша — сам корень, и mkdir по нему обрубил бы цепочку с ACCESS_DENIED.
        if (!is_sep(path[i]) || is_sep(path[i - 1])) continue;
        if (!make_dir(path.substr(0, i))) return false;
    }
    // За корнем ничего нет: CreateDirectoryW("D:\\") даёт ACCESS_DENIED, а не ALREADY_EXISTS, и
    // явно заданный каталог сейвов молча уехал бы в фолбэк.
    if (end <= root) return is_dir(path);
    return make_dir(path.substr(0, end));
}

} // namespace platform
