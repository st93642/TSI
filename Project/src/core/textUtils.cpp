#include "textUtils.h"

#include <cctype>
#include <charconv>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

constexpr int DECIMAL_BASE = 10;
constexpr int PRICE_DECIMALS_MAX = 2;
constexpr int32_t CENTS_PER_EURO = 100;
constexpr int32_t MONTHS_PER_YEAR = 12;
constexpr int32_t LEAP_CYCLE_YEARS = 4;
constexpr int32_t CENTURY_YEARS = 100;
constexpr int32_t LEAP_SKIP_YEARS = 400;
constexpr int32_t FEBRUARY = 2;
constexpr int32_t DATE_DAY_MIN = 1;
constexpr int32_t MONTH_MIN = 1;

const int32_t MONTH_DAYS[MONTHS_PER_YEAR] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

std::string format(const char *fmt, ...)
{
	char buf[512];
	va_list args;
	va_start(args, fmt);
	vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);
	return buf;
}

bool isDigit(char c)
{
	return isdigit((unsigned char)c) != 0;
}

static int foldAscii(char c)
{
	return tolower((unsigned char)c);
}

/* Reads unsigned digits; returns where they end, or NULL for no digits or int32_t overflow. */
static const char *parseDigits(const char *text, int32_t *value)
{
	const std::from_chars_result result = std::from_chars(text, text + strlen(text), *value);
	if (!isDigit(text[0]) || result.ec != std::errc())
		return NULL;
	return result.ptr;
}

bool parseIntText(const char *text, int32_t *value)
{
	int32_t parsed = 0;
	const char *rest = parseDigits(text, &parsed);
	if (rest == NULL || rest[0] != '\0')
		return false;
	*value = parsed;
	return true;
}

std::string formatPrice(int32_t cents)
{
	return format("%ld.%02ld", (long)(cents / CENTS_PER_EURO), (long)(cents % CENTS_PER_EURO));
}

bool parsePrice(const char *text, int32_t *cents)
{
	int32_t euros = 0;
	int32_t fraction = 0;
	const char *rest = parseDigits(text, &euros);
	if (rest != NULL && rest[0] == '.')
	{
		const char *end = parseDigits(rest + 1, &fraction);
		const ptrdiff_t decimals = end != NULL ? end - rest - 1 : 0;
		if (decimals < 1 || decimals > PRICE_DECIMALS_MAX)
			return false;
		if (decimals == 1)
			fraction *= DECIMAL_BASE;
		rest = end;
	}
	if (rest == NULL || rest[0] != '\0' || euros > (INT32_MAX - fraction) / CENTS_PER_EURO)
		return false;
	*cents = euros * CENTS_PER_EURO + fraction;
	return true;
}

int32_t compareInt32(int32_t left, int32_t right)
{
	return (left > right) - (left < right);
}

int32_t compareFolded(const char *left, const char *right)
{
	for (size_t i = 0;; ++i)
	{
		const int32_t diff = compareInt32(foldAscii(left[i]), foldAscii(right[i]));
		if (diff != 0 || left[i] == '\0')
			return diff;
	}
}

bool containsFolded(const char *text, const char *pattern)
{
	if (pattern[0] == '\0')
		return true;
	for (size_t i = 0; text[i] != '\0'; ++i)
	{
		size_t j = 0;
		while (pattern[j] != '\0' && foldAscii(text[i + j]) == foldAscii(pattern[j]))
			++j;
		if (pattern[j] == '\0')
			return true;
	}
	return false;
}

const char *pluralWord(size_t count, const char *singular, const char *plural)
{
	return count == 1 ? singular : plural;
}

bool failf(char *error, const char *format, ...)
{
	va_list args;
	if (error == NULL)
		return false;
	va_start(args, format);
	vsnprintf(error, ERROR_CAPACITY, format, args);
	va_end(args);
	return false;
}

static bool isLeapYear(int32_t year)
{
	return (year % LEAP_CYCLE_YEARS == 0 && year % CENTURY_YEARS != 0) ||
		   year % LEAP_SKIP_YEARS == 0;
}

static int32_t monthDays(int32_t year, int32_t month)
{
	return MONTH_DAYS[month - 1] + (month == FEBRUARY && isLeapYear(year) ? 1 : 0);
}

bool isValidDate(Date date)
{
	return date.year >= YEAR_MIN && date.year <= YEAR_MAX && date.month >= MONTH_MIN &&
		   date.month <= MONTHS_PER_YEAR && date.day >= DATE_DAY_MIN &&
		   date.day <= monthDays(date.year, date.month);
}

/* Accept exactly DD.MM.YYYY with ASCII digits and leading zeros. */
bool parseDate(const char *text, Date *date)
{
	if (strlen(text) != 10 || text[2] != '.' || text[5] != '.')
		return false;
	for (size_t i = 0; i < 10; ++i)
	{
		if (i != 2 && i != 5 && (text[i] < '0' || text[i] > '9'))
			return false;
	}
	Date value = {};
	value.day = (text[0] - '0') * 10 + text[1] - '0';
	value.month = (text[3] - '0') * 10 + text[4] - '0';
	value.year =
		(text[6] - '0') * 1000 + (text[7] - '0') * 100 + (text[8] - '0') * 10 + text[9] - '0';
	if (!isValidDate(value))
		return false;
	*date = value;
	return true;
}

std::string formatDate(Date date)
{
	if (isEmptyDate(date))
		return "none";
	return format("%02d.%02d.%04d", (int)date.day, (int)date.month, (int)date.year);
}
