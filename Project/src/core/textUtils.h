#ifndef TEXT_UTILS_H
#define TEXT_UTILS_H

#include "dataTypes.h"

#include <cstddef>
#include <cstdint>
#include <string>

bool isDigit(char c);
/* On false, the output is unchanged. */
bool parseIntText(const char *text, int32_t *value);
/* On false, the output is unchanged. */
bool parsePrice(const char *text, int32_t *cents);
std::string formatPrice(int32_t cents);
int32_t compareInt32(int32_t left, int32_t right);
int32_t compareFolded(const char *left, const char *right);
bool containsFolded(const char *text, const char *pattern);
const char *pluralWord(size_t count, const char *singular, const char *plural);
std::string format(const char *fmt, ...);
bool failf(char *error, const char *format, ...);

bool isValidDate(Date date);
/* On false, the output is unchanged. */
bool parseDate(const char *text, Date *date);
std::string formatDate(Date date);

#endif /* TEXT_UTILS_H */
