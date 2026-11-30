# /// script
# requires-python = ">=3.10"
# dependencies = ["lunar-python>=1.4"]
# ///
import calendar
import datetime as dt
import subprocess
from pathlib import Path
from lunar_python import Solar

ROOT=Path(__file__).resolve().parents[1]
binary=Path('/tmp/photopainter-tests/calendar_cli')
subprocess.run(['c++','-std=c++17','-I'+str(ROOT/'include'),str(ROOT/'tests/calendar_cli.cpp'),'-o',str(binary)],check=True)
dates={dt.date(y,m,d) for y in (2000,2023,2024,2025,2026,2027,2030,2050,2099) for m in range(1,13) for d in (1,15,calendar.monthrange(y,m)[1])}
dates.update(dt.date(2025,7,25)+dt.timedelta(days=i) for i in range(-2,33))
dates.update(dt.date(2026,2,17)+dt.timedelta(days=i) for i in range(-3,4))
dates=sorted(dates)
result=subprocess.run([str(binary)],input='\n'.join(d.isoformat() for d in dates)+'\n',capture_output=True,text=True,check=True)
for date,got in zip(dates,result.stdout.splitlines()):
    lunar=Solar.fromYmd(date.year,date.month,date.day).getLunar()
    expected=f'{lunar.getYearInGanZhi()}年 {lunar.getMonthInChinese()}月{lunar.getDayInChinese()}|{lunar.getJieQi() or lunar.getPrevJieQi(True).getName()}'
    assert got==expected,(date,got,expected)
print(f'PASS: {len(dates)} lunar/solar-term dates, leap months, Chinese New Year, Gregorian leap years and range endpoints.')
