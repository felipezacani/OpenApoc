#include "game/state/gametime.h"
#include "library/strings_format.h"

namespace OpenApoc
{

namespace
{

struct CalendarDate
{
	int64_t year;
	unsigned int month; // 1-12
	unsigned int day;   // 1-31
};

// Days since 1970-01-01 of a (proleptic Gregorian) date, see
// https://howardhinnant.github.io/date_algorithms.html#days_from_civil
constexpr int64_t daysFromCivil(int64_t year, unsigned int month, unsigned int day)
{
	year -= month <= 2;
	const int64_t era = (year >= 0 ? year : year - 399) / 400;
	const auto yearOfEra = static_cast<unsigned int>(year - era * 400);
	const unsigned int dayOfYear = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
	const unsigned int dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
	return era * 146097 + static_cast<int64_t>(dayOfEra) - 719468;
}

// Inverse of daysFromCivil(), see
// https://howardhinnant.github.io/date_algorithms.html#civil_from_days
constexpr CalendarDate civilFromDays(int64_t days)
{
	days += 719468;
	const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
	const auto dayOfEra = static_cast<unsigned int>(days - era * 146097);
	const unsigned int yearOfEra =
	    (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
	const unsigned int dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
	const unsigned int monthIndex = (5 * dayOfYear + 2) / 153; // 0 = March
	const unsigned int day = dayOfYear - (153 * monthIndex + 2) / 5 + 1;
	const unsigned int month = monthIndex < 10 ? monthIndex + 3 : monthIndex - 9;
	return {static_cast<int64_t>(yearOfEra) + era * 400 + (month <= 2), month, day};
}

// 0 = Sunday, 1 = Monday ... 6 = Saturday
constexpr unsigned int weekdayFromDays(int64_t days)
{
	return static_cast<unsigned int>(days >= -4 ? (days + 4) % 7 : (days + 5) % 7 + 6);
}

// The game starts at midnight on Tuesday the 7th of March 2084
constexpr CalendarDate GAME_START = {2084, 3, 7};
constexpr int64_t GAME_START_DAYS =
    daysFromCivil(GAME_START.year, GAME_START.month, GAME_START.day);

// Days since 1970-01-01 of the given game time
int64_t ticksToDays(uint64_t ticks) { return GAME_START_DAYS + ticks / TICKS_PER_DAY; }

// The game considers Monday to be the first day of the week
int64_t mondayOnOrBefore(int64_t days) { return days - (weekdayFromDays(days) + 6) % 7; }

unsigned int secondOfDay(uint64_t ticks) { return (ticks % TICKS_PER_DAY) / TICKS_PER_SECOND; }

const UString &monthName(unsigned int month)
{
	static const UString months[] = {tr("January"), tr("February"), tr("March"),
	                                 tr("April"),   tr("May"),      tr("June"),
	                                 tr("July"),    tr("August"),   tr("September"),
	                                 tr("October"), tr("November"), tr("December")};
	return months[month - 1];
}

const UString &weekdayName(unsigned int weekday)
{
	static const UString weekdays[] = {tr("Sunday"),   tr("Monday"), tr("Tuesday"), tr("Wednesday"),
	                                   tr("Thursday"), tr("Friday"), tr("Saturday")};
	return weekdays[weekday];
}

const UString &dayName(unsigned int day)
{
	static const UString days[] = {
	    tr("1st"),  tr("2nd"),  tr("3rd"),  tr("4th"),  tr("5th"),  tr("6th"),  tr("7th"),
	    tr("8th"),  tr("9th"),  tr("10th"), tr("11th"), tr("12th"), tr("13th"), tr("14th"),
	    tr("15th"), tr("16th"), tr("17th"), tr("18th"), tr("19th"), tr("20th"), tr("21st"),
	    tr("22nd"), tr("23rd"), tr("24th"), tr("25th"), tr("26th"), tr("27th"), tr("28th"),
	    tr("29th"), tr("30th"), tr("31st")};
	return days[day - 1];
}

} // namespace

GameTime::GameTime(uint64_t ticks) : ticks(ticks){};

UString GameTime::getLongTimeString() const
{
	return format("{0:02}:{1:02}:{2:02}", getHours(), getMinutes(), getSeconds());
}

UString GameTime::getShortTimeString() const
{
	return format("{0:02}:{1:02}", getHours(), getMinutes());
}

UString GameTime::getLongDateString() const
{
	const auto days = ticksToDays(this->ticks);
	const auto date = civilFromDays(days);
	return format("{0}, {1} {2}, {3}", weekdayName(weekdayFromDays(days)), dayName(date.day),
	              monthName(date.month), date.year);
}

UString GameTime::getShortDateString() const
{
	const auto date = civilFromDays(ticksToDays(this->ticks));
	return format("{0} {1}, {2}", dayName(date.day), monthName(date.month), date.year);
}

UString GameTime::getWeekString() const { return format(tr("Week {0}"), getWeek()); }

unsigned int GameTime::getMonth() const
{
	const auto date = civilFromDays(ticksToDays(this->ticks));
	return static_cast<unsigned int>((date.year - GAME_START.year) * 12 + date.month -
	                                 GAME_START.month);
}

unsigned int GameTime::getWeek() const
{
	const auto firstMonday = mondayOnOrBefore(GAME_START_DAYS);
	const auto lastMonday = mondayOnOrBefore(ticksToDays(this->ticks));
	return static_cast<unsigned int>((lastMonday - firstMonday) / 7 + 1);
}

unsigned int GameTime::getFirstDayOfCurrentWeek() const
{
	return civilFromDays(mondayOnOrBefore(ticksToDays(this->ticks))).day;
}

unsigned int GameTime::getLastDayOfCurrentWeek() const
{
	const auto days = ticksToDays(this->ticks);
	const unsigned int dayOfWeek = weekdayFromDays(days);
	const unsigned int daysBeforeWeekEnd = dayOfWeek == 0 ? 0 : 7 - dayOfWeek; // 0 = Sunday
	return civilFromDays(days + daysBeforeWeekEnd).day;
}

unsigned int GameTime::getLastDayOfCurrentMonth() const
{
	const auto date = civilFromDays(ticksToDays(this->ticks));
	const auto nextMonthYear = date.month == 12 ? date.year + 1 : date.year;
	const auto nextMonth = date.month == 12 ? 1 : date.month + 1;
	return civilFromDays(daysFromCivil(nextMonthYear, nextMonth, 1) - 1).day;
}

unsigned int GameTime::getDay() const { return (this->ticks + TICKS_PER_DAY) / TICKS_PER_DAY; }

unsigned int GameTime::getMonthDay() const { return civilFromDays(ticksToDays(this->ticks)).day; }

unsigned int GameTime::getHours() const { return secondOfDay(this->ticks) / 3600; }

unsigned int GameTime::getMinutes() const { return secondOfDay(this->ticks) / 60 % 60; }

unsigned int GameTime::getSeconds() const { return secondOfDay(this->ticks) % 60; }

unsigned int GameTime::getTicksBetween(unsigned int fromDays, unsigned int fromHours,
                                       unsigned int fromMinutes, unsigned int fromSeconds,
                                       unsigned int toDays, unsigned int toHours,
                                       unsigned int toMinutes, unsigned int toSeconds) const
{
	if (fromDays <= toDays && fromHours <= toHours && fromMinutes <= toMinutes &&
	    fromSeconds < toSeconds)
	{
		unsigned int days_diff_in_ticks = (toDays - fromDays) * TICKS_PER_DAY;
		unsigned int hours_diff_in_ticks = (toHours - fromHours) * TICKS_PER_HOUR;
		unsigned int minutes_diff_in_ticks = (toMinutes - fromMinutes) * TICKS_PER_MINUTE;
		unsigned int seconds_diff_in_ticks = (toSeconds - fromSeconds) * TICKS_PER_SECOND;

		return days_diff_in_ticks + hours_diff_in_ticks + minutes_diff_in_ticks +
		       seconds_diff_in_ticks;
	}
	else
		return 0;
}

uint64_t GameTime::getTicks() const { return ticks; }

bool GameTime::secondPassed() const { return secondPassedFlag; }

bool GameTime::fiveMinutesPassed() const { return fiveMinutesPassedFlag; }

bool GameTime::hourPassed() const { return hourPassedFlag; }

bool GameTime::dayPassed() const { return dayPassedFlag; }

bool GameTime::weekPassed() const { return weekPassedFlag; }

void GameTime::clearFlags()
{
	secondPassedFlag = false;
	fiveMinutesPassedFlag = false;
	hourPassedFlag = false;
	dayPassedFlag = false;
	weekPassedFlag = false;
}

void GameTime::addTicks(uint64_t ticks)
{
	this->ticks += ticks;
	uint64_t secondTicks = this->ticks % (TICKS_PER_SECOND);
	uint64_t fiveMinutesTicks = this->ticks % (5 * TICKS_PER_MINUTE);
	if (fiveMinutesTicks < ticks)
	{
		secondPassedFlag = true;
		fiveMinutesPassedFlag = true;
		uint64_t hourTicks = this->ticks % TICKS_PER_HOUR;
		if (hourTicks < ticks)
		{
			hourPassedFlag = true;
			uint64_t dayTicks = this->ticks % TICKS_PER_DAY;
			if (dayTicks < ticks)
			{
				uint64_t days = this->ticks / TICKS_PER_DAY;
				dayPassedFlag = true;
				// game starts on Tuesday, so week rolls on day 6
				if (days % 7 == 6)
				{
					weekPassedFlag = true;
				}
			}
		}
	}
	else
	{
		if (secondTicks < ticks)
		{
			secondPassedFlag = true;
		}
	}
}

GameTime GameTime::midday() { return GameTime(TICKS_PER_HOUR * 12); }
} // namespace OpenApoc
