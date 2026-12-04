// Host stub: NVS in memory (namespace/key -> bytes)
#pragma once
#include <map>
#include <string>
#include <vector>
#include <stdint.h>
#include <string.h>
class Preferences {
public:
	static std::map<std::string, std::vector<uint8_t>> &Store() { static std::map<std::string, std::vector<uint8_t>> s; return s; }
	bool begin(const char *ns, bool readOnly = false) { _ns = ns; _ro = readOnly; return true; }
	void end() {}
	bool isKey(const char *k) { return Store().count(_ns + "/" + k) > 0; }
	uint8_t getUChar(const char *k, uint8_t d = 0) { auto it = Store().find(_ns + "/" + k); return it == Store().end() ? d : it->second[0]; }
	uint16_t getUShort(const char *k, uint16_t d = 0) { auto it = Store().find(_ns + "/" + k); return it == Store().end() ? d : (uint16_t)(it->second[0] | (it->second[1] << 8)); }
	size_t getBytesLength(const char *k) { auto it = Store().find(_ns + "/" + k); return it == Store().end() ? 0 : it->second.size(); }
	size_t getBytes(const char *k, void *buf, size_t len) {
		auto it = Store().find(_ns + "/" + k);
		if (it == Store().end() || it->second.size() > len) return 0;
		memcpy(buf, it->second.data(), it->second.size());
		return it->second.size();
	}
	size_t putBytes(const char *k, const void *buf, size_t len) {
		if (_ro) return 0;
		const uint8_t *b = (const uint8_t *)buf;
		Store()[_ns + "/" + k] = std::vector<uint8_t>(b, b + len);
		return len;
	}
	size_t putUChar(const char *k, uint8_t v) { if (_ro) return 0; Store()[_ns + "/" + k] = {v}; return 1; }
	size_t putUShort(const char *k, uint16_t v) { if (_ro) return 0; Store()[_ns + "/" + k] = {(uint8_t)v, (uint8_t)(v >> 8)}; return 2; }
private:
	std::string _ns;
	bool _ro = false;
};
