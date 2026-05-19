import serial
import turtle
import re
import time

# ================= 1. الإعدادات الهندسية =================
PAPER_WIDTH_MM = 210.0      # عرض A4
PAPER_HEIGHT_MM = 297.0     # طول A4
STEP_RESOLUTION_MM = 0.04   # دقة الماكينة (كم ملي لكل نبضة)

# معامل التكبير: كل 1 مللي في الحقيقة = 2 بيكسل على الشاشة
PIXELS_PER_MM = 2.0  

7# حساب الإزاحة لتوسيط الورقة في شاشة بايثون
OFFSET_X = - (PAPER_WIDTH_MM * PIXELS_PER_MM) / 2
OFFSET_Y = - (PAPER_HEIGHT_MM * PIXELS_PER_MM) / 2

GCODE_FILE = "test5_0004.gcode" # تأكد من اسم ملفك هنا

# ================= 2. إعداد الشاشة والقلم =================
screen = turtle.Screen()
screen.title("CNC Digital Twin - Centered A4")
screen.setup(width=900, height=900)
screen.tracer(0) # لتسريع رسم حدود الورقة

pen = turtle.Turtle()
pen.shape("circle")
pen.shapesize(0.2)
pen.speed(0)

# ================= 3. دالة رسم الورقة (البرواز) =================
def draw_a4_paper():
    paper = turtle.Turtle()
    paper.hideturtle()
    paper.speed(0)
    paper.color("gray")
    paper.penup()
    paper.goto(OFFSET_X, OFFSET_Y) 
    paper.pendown()
    # رسم مستطيل يمثل الـ A4
    for _ in range(2):
        paper.forward(PAPER_WIDTH_MM * PIXELS_PER_MM)
        paper.left(90)
        paper.forward(PAPER_HEIGHT_MM * PIXELS_PER_MM)
        paper.left(90)
    screen.update()
    print(f"تم رسم حدود ورقة A4. نقطة الصفر تبدأ من {OFFSET_X, OFFSET_Y}")

draw_a4_paper()

# ================= 4. الاتصال بالسيريال بورت =================
try:
    # تأكد إن COM2 هو البورت المربوط بـ Proteus
    cnc_port = serial.Serial('COM2', 9600, timeout=0.01)
    print("تم الاتصال بالماكينة بنجاح.")
    time.sleep(2) # انتظار استقرار الاتصال
except Exception as e:
    print(f"خطأ في الاتصال: {e}")
    exit()

# ================= 5. قراءة ملف G-code =================
try:
    with open(GCODE_FILE, 'r') as file:
        gcode_lines = file.readlines()
except FileNotFoundError:
    print(f"خطأ: الملف {GCODE_FILE} غير موجود.")
    exit()

# متغيرات الحالة
current_line_index = 0
serial_buffer = ""
waiting_for_ok = False 
current_x_mm = 0.0
current_y_mm = 0.0
is_pen_down = 0

# ================= 6. منطق الإرسال والرسم =================

def send_next_gcode():
    global current_line_index, waiting_for_ok, is_pen_down, current_x_mm, current_y_mm
    
    while current_line_index < len(gcode_lines):
        line = gcode_lines[current_line_index].strip()
        current_line_index += 1
        
        # تجاهل السطور الفاضية والتعليقات
        if not line or line.startswith('(') or line.startswith(';'):
            continue

        # البحث عن الإحداثيات باستخدام Regex
        match_x = re.search(r'X([0-9\.\-]+)', line)
        match_y = re.search(r'Y([0-9\.\-]+)', line)
        match_z = re.search(r'Z([0-9\.\-]+)', line)
        
        if match_z:
            is_pen_down = 1 if float(match_z.group(1)) < 0 else 0

        if match_x: current_x_mm = float(match_x.group(1))
        if match_y: current_y_mm = float(match_y.group(1))
        # قسمة الرقم على 3.7795 لتحويله من بيكسل داخلي إلى ملليمتر حقيقي
        #if match_x: current_x_mm = float(match_x.group(1)) / 3.7795
        #if match_y: current_y_mm = float(match_y.group(1)) / 3.7795

        
        # تحويل المليمترات إلى نبضات للمايكروكنترولر
        steps_x = int(current_x_mm / STEP_RESOLUTION_MM)
        steps_y = int(current_y_mm / STEP_RESOLUTION_MM)
        
        command = f"<{steps_x},{steps_y},{is_pen_down}>\n"
        
        # إرسال الأمر للـ 8051
        for char in command:
            cnc_port.write(char.encode('utf-8'))
            time.sleep(0.001)
            
        waiting_for_ok = True 
        print(f"إرسال هدف: {command.strip()}")
        return 

    print("====== تمت عملية الرسم بنجاح! ======")
    def listen_and_draw():
    global serial_buffer, waiting_for_ok
    
    if cnc_port.in_waiting > 0:
        try:
            chars = cnc_port.read(cnc_port.in_waiting).decode('utf-8', errors='ignore')
            for c in chars:
                # مقدار الحركة لكل نبضة بناءً على التكبير
                move_step = STEP_RESOLUTION_MM 
                
                if c == 'r': pen.setx(pen.xcor() + move_step)
                elif c == 'l': pen.setx(pen.xcor() - move_step)
                elif c == 'u': pen.sety(pen.ycor() + move_step)
                elif c == 'd': pen.sety(pen.ycor() - move_step)
                elif c == 'p': pen.pendown()
                elif c == 'o': pen.penup()
                else:
                    serial_buffer += c
                    if '\n' in serial_buffer:
                        if "OK" in serial_buffer:
                            waiting_for_ok = False 
                            serial_buffer = ""
                            send_next_gcode() 
                        serial_buffer = ""
        except: pass
    
    screen.update() # تحديث الرسمة على الشاشة
    screen.ontimer(listen_and_draw, 1)

# ================= 7. تشغيل النظام =================

# 1. ارفع القلم في البداية
pen.penup()
# 2. اذهب فوراً لركن الورقة (نقطة الصفر)
pen.goto(OFFSET_X, OFFSET_Y) 
# 3. ابدأ الرسم
pen.color("blue")
send_next_gcode()
listen_and_draw()

turtle.done()
