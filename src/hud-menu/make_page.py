"""HudMenu's page file, manifest and texts (numbers as hud_menu_plugin.cpp). usage: make_page.py FOLDER"""
import sys, zipfile
from pathlib import Path
out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
TEXT = {1: 'HUD', 2: '안전운전 업데이트하기', 3: '계기판 종류', 4: '6WA 사용', 5: '6WB 사용', 6: '차와 다르면 안내가 안 보여요', 7: '여기서 언제든 다시 바꿀 수 있어요'}
T = lambda i: 3400 + i
GREY = '<properties><property id="1" value="false"/><property id="2" value="false"/></properties>'
label = lambda i, m, t='', p=GREY: '          <label id="%d" model="%d" text="%s">%s</label>' % (i, m, t, p)
button = lambda i, a, m, t: '          <button id="%d" action="%d" model="%d" text="%s"/>' % (i, a, m, t)
both = lambda i, ra, go, target: '      <combinedAction id="%d"><actions><raAction id="%d"/><hmiAction id="%d" target="%d"/></actions></combinedAction>' % (i, ra, go, target)
data = [3301, 3302, 3303, 3304, 3305, 3306] + list(range(3310, 3320))
x = ['<?xml version="1.0" encoding="UTF-8"?>', '<pluginApps>', '  <pluginApp applicationType="VehicleInformation" applicationWeight="201" text="HUD">',
     '    <entryButton id="3100" action="3210" model="%d"/>' % T(1), '    <actions>', '      <hmiAction id="3210" target="310"/>', '      <raAction id="3201"/>', '      <raAction id="3202"/>',
     '      <hmiAction id="3203" target="312"/>', both(3214, 3204, 3224, 311), both(3215, 3205, 3225, 310), both(3216, 3206, 3226, 310), '    </actions>', '    <models>']
x += ['      <textIdModel id="%d" textId="%d" preinst="false"/>' % (T(i), i) for i in TEXT] + ['      <raDataModel id="%d"/>' % i for i in data] + ['    </models>', '    <hmiStates>']
def state(i, parent, title, parts):
    x.extend(['      <hmiState id="%d"%s textModel="%d" text="%s">' % (i, ' parentId="%d"' % parent if parent else '', T(title), TEXT[title]), '        <components>'] + parts + ['        </components>', '      </hmiState>'])
state(310, 0, 1, [button(3101, 3201, 3301, ''), button(3102, 3202, 3302, ''), button(3103, 3203, 3303, ''), button(3104, 3214, T(2), TEXT[2]), label(3105, 3304), label(3106, 3305)])
state(311, 310, 2, [label(3110 + k, 3310 + k, '', '<properties><property id="3" value="false"/></properties>') for k in range(10)])
state(312, 310, 3, [label(3120, 3306), button(3121, 3215, T(4), TEXT[4]), button(3122, 3216, T(5), TEXT[5]), label(3123, T(6), TEXT[6]), label(3124, T(7), TEXT[7])])
x += ['    </hmiStates>', '  </pluginApp>', '</pluginApps>', '']
w = lambda n, s: (out / n).write_bytes(s.encode('utf-8'))
w('HudMenu.xml', '\n'.join(x))
w('HudMenu.manifest', """<?xml version="1.0" encoding="UTF-8"?>
<plugin>
  <name>HudMenu</name>
  <type>App</type>
  <file>{pluginDir}/libHudMenu.so</file>
  <config>
    <autoStart>yes</autoStart>
    <dependencies>
      <pluginAppConnector>
        <type>Etch</type>
        <id>228</id>
        <asyncCallbacks>yes</asyncCallbacks>
      </pluginAppConnector>
    </dependencies>
    <parameters>
      <DescFile>{pluginDir}/HudMenu.xml</DescFile>
      <TextDBFile>{pluginDir}/HudMenu_ALL_Texts.zip</TextDBFile>
      <ImageDBFile>{pluginDir}/HudMenu_ALL_Images.zip</ImageDBFile>
    </parameters>
  </config>
</plugin>
""")
with zipfile.ZipFile(out / 'HudMenu_ALL_Texts.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    for g in ('ko', 'de', 'en-UK', 'en-US', 'es-US', 'es-ES', 'fr-FR', 'fr-CA', 'it', 'pt', 'pl', 'ru'):   # compressed, else the names stay empty (car 12-15)
        z.writestr(zipfile.ZipInfo(g + '.txt', (2027, 1, 1, 0, 0, 0)), '100000=%s\n' % g + ''.join('%d=%s\n' % t for t in TEXT.items()), zipfile.ZIP_DEFLATED)
with zipfile.ZipFile(out / 'HudMenu_ALL_Images.zip', 'w'): pass