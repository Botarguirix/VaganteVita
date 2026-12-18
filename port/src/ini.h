// Lector y escritor de .ini propio (código propio, sin dependencias).
// Formato: [sección], clave = valor, comentarios con ; o # al principio de línea. Claves y secciones sin distinguir mayúsculas.
// Sirve para la configuración del port (ux0:data/vagante/config/config.ini) y, en la fase 2, para Config e Input del original.
#pragma once
#include <map>
#include <string>

class Ini {
public:
    bool load(const char* path);                 // false si no existe o no se puede leer
    bool loadFromMemory(const char* text, size_t len);
    bool save(const char* path) const;           // reescribe el archivo entero (sin comentarios)
    bool has(const std::string& sec, const std::string& key) const;
    std::string get(const std::string& sec, const std::string& key, const std::string& def = "") const;
    int getInt(const std::string& sec, const std::string& key, int def) const;
    float getFloat(const std::string& sec, const std::string& key, float def) const;
    bool getBool(const std::string& sec, const std::string& key, bool def) const;   // 1/0, si/no, true/false, on/off
    void set(const std::string& sec, const std::string& key, const std::string& value);
    size_t size() const;
private:
    static std::string lower(std::string s);
    std::map<std::string, std::map<std::string, std::string>> data_;
};
