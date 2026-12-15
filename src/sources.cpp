#include "sources.h"
#include "musicassistant.h"

std::unique_ptr<Provider> defaultSource() {
    return std::make_unique<MusicAssistant>();
}
