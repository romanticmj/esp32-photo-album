# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10", "lunar-python>=1.4"]
# ///
"""Generate small redistributable font bitmaps and deterministic lunar/solar-term tables."""
import argparse
import datetime as dt
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from lunar_python import Lunar, LunarYear, Solar

ROOT = Path(__file__).resolve().parents[1]
TERMS = '小寒 大寒 立春 雨水 惊蛰 春分 清明 谷雨 立夏 小满 芒种 夏至 小暑 大暑 立秋 处暑 白露 秋分 寒露 霜降 立冬 小雪 大雪 冬至'.split()
LABELS = ('星期一星期二星期三星期四星期五星期六星期日MON TUE WED THU FRI SAT SUN'
          '今日天气北京晴朗多云转晴阴天有雾小雨有雨降雪雷阵雨天气未更新湿度过去的今天'
          '出门带上小雨伞踩水坑要穿雨靴羽绒服裹成小粽子手套帽子都戴好出门记得穿小马甲'
          '今天适合晒太阳薄外套刚刚好去公园跑两圈吧短袖出发啦记得多喝水哦防晒帽戴起来'
          '躲开大太阳今天也要元气满满开心玩耍每一刻农历甲乙丙丁戊己庚辛壬癸子丑寅卯辰巳午未申酉戌亥'
          '年闰正二三四五六七八九十冬腊月初廿卅一日宜开心玩耍照片更新模式设备地址上传完成按键退出连接失败'
          '电量低请充电本轮剩张已播完补充新照片后继续欣赏向，室内传感器未连接'
          + ''.join(TERMS) + ' ·°~%-?' + ''.join(chr(i) for i in range(32,127)))

def fonts(path):
    chars = sorted(set(LABELS), key=ord)
    out = ['#pragma once', '#include <cstdint>', '#include "graphics.h"']
    for size in (14, 17, 20, 26, 84):
        font = ImageFont.truetype(str(path), size)
        if hasattr(font, 'set_variation_by_axes'):
            font.set_variation_by_axes([600])
        glyphs, bits = [], []
        for ch in (list('0123456789') if size == 84 else sorted(set(chars) | {chr(cp) for cp in range(0x4e00,0xa000)},key=ord) if size == 14 else chars):
            width = max(1, int(round(font.getlength(ch))))
            im = Image.new('1', (width, size))
            draw = ImageDraw.Draw(im)
            bb = draw.textbbox((0, 0), ch, font=font)
            draw.text(((width - bb[2] + bb[0]) // 2 - bb[0], (size - bb[3] + bb[1]) // 2 - bb[1]), ch, font=font, fill=1)
            offset = len(bits)
            for y in range(size):
                for start in range(0, width, 8):
                    byte = sum((1 << (7-i)) for i in range(8) if start+i < width and im.getpixel((start+i, y)))
                    bits.append(byte)
            glyphs.append(f'{{{ord(ch)},{offset},{width},{width}}}')
        out += [f'inline constexpr uint8_t bits{size}[]={{'+','.join(map(str,bits))+'};',
                f'inline constexpr Glyph glyphs{size}[]={{'+','.join(glyphs)+'};',
                f'inline constexpr BitmapFont font{size}={{{size},{len(glyphs)},glyphs{size},bits{size}}};']
    (ROOT/'include/font_assets.h').write_text('\n'.join(out)+'\n')

def epoch_day(solar):
    return (dt.date(solar.getYear(),solar.getMonth(),solar.getDay())-dt.date(1970,1,1)).days

def calendar():
    years, terms = [], {}
    alias={'DONG_ZHI':'冬至','DA_XUE':'大雪','XIAO_HAN':'小寒','DA_HAN':'大寒','LI_CHUN':'立春','YU_SHUI':'雨水','JING_ZHE':'惊蛰'}
    for y in range(1999,2101):
        obj=LunarYear.fromYear(y)
        months=[m for m in obj.getMonths() if m.getYear()==y]
        assert len(months)==12+(obj.getLeapMonth()!=0)
        mask=sum((1<<i) for i,m in enumerate(months) if m.getDayCount()==30)
        years.append(f'{{{epoch_day(Lunar.fromYmd(y,1,1).getSolar())},{mask},{obj.getLeapMonth()}}}')
        table=Solar.fromYmd(y,6,1).getLunar().getJieQiTable()
        year_terms={}
        for name, solar in table.items():
            name=alias.get(name,name)
            if name in TERMS and solar.getYear()==y:
                year_terms[epoch_day(solar)]=TERMS.index(name)
        assert len(year_terms)==24, (y,year_terms)
        terms.update(year_terms)
    out=['#pragma once','#include <cstdint>',
         'struct LunarYearData { int32_t start; uint16_t months; uint8_t leap; };',
         'struct SolarTermData { int32_t day; uint8_t index; };',
         'inline constexpr int kFirstLunarYear=1999;',
         'inline constexpr LunarYearData kLunarYears[]={'+','.join(years)+'};',
         'inline constexpr SolarTermData kSolarTerms[]={'+','.join(f'{{{d},{i}}}' for d,i in sorted(terms.items()))+'};',
         'inline constexpr const char* kTermNames[]={'+','.join('"'+t+'"' for t in TERMS)+'};']
    (ROOT/'include/calendar_assets.h').write_text('\n'.join(out)+'\n')

if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--font',type=Path,required=True)
    args=parser.parse_args(); fonts(args.font); calendar()
    print('Generated Chinese fonts and lunar/solar-term data for 2000–2099.')
