
#define LEVEL_ERROR		0x00000001
#define LEVEL_INFO		0x00000002
#define LEVEL_DEBUG		0x00000003

#define LOG_ERROR(fmt, ...) log_event(LEVEL_ERROR, "[MiFastEngineSvc]%hs(%d)!"##fmt, __FUNCTION__, __LINE__, __VA_ARGS__)
#define LOG_INFO(fmt, ...)	log_event(LEVEL_INFO, "[MiFastEngineSvc]%hs(%d)!"##fmt, __FUNCTION__, __LINE__, __VA_ARGS__)
#define LOG_DEBUG(fmt, ...) log_event(LEVEL_DEBUG, "[MiFastEngineSvc]%hs(%d)!"##fmt, __FUNCTION__, __LINE__, __VA_ARGS__)

void log_init(const char* log_path_name);
void log_event(int level, const char* format, ...);