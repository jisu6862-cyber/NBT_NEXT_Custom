# SPDX-License-Identifier: GPL-3.0-only
# generate the two dials in Classic RHMI coordinates
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools/build"))
from split_screen import HIDDEN, position

PAGE_TITLE = "Boost"
HEADER = "Boost and Torque"
BOOST_CAPTION = "Boost (bar)"
TORQUE_CAPTION = "Torque (Nm)"
BOOST_SCALE = ["0", "0.5", "1", "1.5", "2"]
TORQUE_SCALE = ["0", "160", "320", "480", "640"]
TEXTS = [PAGE_TITLE, BOOST_CAPTION, TORQUE_CAPTION, *BOOST_SCALE, *TORQUE_SCALE[1:], HEADER]
LEFT, RIGHT = 314, 734
# beside iDrive's split screen: both dials end left of the arc that iDrive draws down the page's right edge
SPLIT = {LEFT: 138, RIGHT: 396}
SPLIT_SIZE = 262
CY = 185
POINTS = [(-63,43),(-63,-43),(0,-81),(63,-43),(63,43)]
SPLIT_POINTS = [(-47,34),(-47,-32),(0,-65),(47,-32),(47,34)]
DIGIT_WIDTH = {"0":20,"0.5":49,"1":19,"1.5":49,"2":20,"160":59,"320":59,"480":59,"640":59}


def write(output):
    tree = ET.Element("pluginApps")
    app = ET.SubElement(tree,"pluginApp",applicationType="VehicleInformation",applicationWeight="200",text=PAGE_TITLE)
    ET.SubElement(app,"entryButton",id="1",action="2",model="3")
    actions=ET.SubElement(app,"actions")
    ET.SubElement(actions,"hmiAction",id="2",target="10",targetModel="5")
    models=ET.SubElement(app,"models")
    ET.SubElement(models,"textIdModel",id="3",textId="1",preinst="false")
    ET.SubElement(models,"raIntModel",id="5",value="10")
    for model, image in ((31, 55000), (33, 55000), (35, 55100), (36, 55100)):
        ET.SubElement(models,"imageIdModel",id=str(model),imageId=str(image))
    for model in (32,34):
        ET.SubElement(models,"raDataModel",id=str(model))
    text_models = {}
    for idx, text in enumerate(TEXTS[1:],2):
        text_models[text] = idx+50
        ET.SubElement(models,"textIdModel",id=str(idx+50),textId=str(idx))
    ev=ET.SubElement(app,"events")
    ET.SubElement(ev,"focusEvent",id="20",target="10")
    states=ET.SubElement(app,"hmiStates")
    state=ET.SubElement(states,"hmiState",id="10",textModel=str(text_models[HEADER]),text=HEADER)
    ET.SubElement(ET.SubElement(state,"properties"),"property",id="24",value="3")
    components=ET.SubElement(state,"components")
    def widget(kind, model, full, split, w, h, text=None, enabled=True):
        attrs=dict(id=str(100+len(components)),model=str(model))
        if text is not None:
            attrs["text"]=text
        props=ET.SubElement(ET.SubElement(components,kind,**attrs),"properties")
        for key,val in ((1,"true" if enabled else "false"),(2,"false"),(3,"true"),(39,0),(9,w),(10,h)):
            ET.SubElement(props,"property",id=str(key),value=str(val))
        position(props, 20, full[0], split[0])
        position(props, 21, full[1], split[1])
    def label(model, text, dial, full, split, ink_width, enabled=True):
        # Classic insets text 16 px from the left edge
        spots = [(cx+dx-ink_width//2-16, CY+dy-20) for cx, (dx, dy) in ((dial, full), (SPLIT[dial], split))]
        widget("label",model,*spots,ink_width+64,42,text,enabled)
    for dial, model, small in ((LEFT, 31, 35), (RIGHT, 33, 36)):
        widget("image",model,(dial-158,CY-158),(HIDDEN,CY-158),316,316)
        half = SPLIT_SIZE//2
        widget("image",small,(HIDDEN,CY-half),(SPLIT[dial]-half,CY-half),SPLIT_SIZE,SPLIT_SIZE)
    for dial, scale in ((LEFT,BOOST_SCALE), (RIGHT,TORQUE_SCALE)):
        for full, split, s in zip(POINTS, SPLIT_POINTS, scale):
            label(text_models[s], s, dial, full, split, DIGIT_WIDTH[s], enabled=False)
    for model, dial, width in ((32, LEFT, 72), (34, RIGHT, 60)):
        label(model, "--", dial, (0, 0), (0, 0), width)
    for dial, text, width in ((LEFT, BOOST_CAPTION, 184), (RIGHT, TORQUE_CAPTION, 206)):
        label(text_models[text], text, dial, (0, 127), (0, 127), width)
    ET.indent(tree,space="  ")
    body = ET.tostring(tree, encoding="unicode").replace(" />", "/>")
    output.write_bytes(('<?xml version="1.0" encoding="UTF-8"?>\n'+body+'\n').encode("utf-8"))


if __name__=="__main__":
    write(HERE/"BoostAndTorque.xml")
