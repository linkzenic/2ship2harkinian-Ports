#pragma once
#include <stdbool.h>
#ifdef __TVOS__
#ifdef __cplusplus
extern "C" {
#endif
void TwoShipTVOS_RestoreLocalFiles(const char* root);
void TwoShipTVOS_RecordLocalFile(const char* path, bool removed);
void TwoShipTVOS_RefreshLocalRecovery(void);
#ifdef __cplusplus
}
#endif
#endif
