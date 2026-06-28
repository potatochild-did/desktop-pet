"""
高级动画帧生成 — 基于区域变形 + 位移映射
走路: 上半身稳定，下半身摇摆 + 弹跳
吃饭: 前倾 + 咀嚼震动 + 点头
睡觉: 压缩 + 呼吸起伏 + Zzz
被抓: 两侧挤压 + 上提 + 轻微晃动
"""
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import os, math

def load_pet():
    return Image.open("pet.png").convert("RGBA")

def save_frame(img, name):
    os.makedirs("frames", exist_ok=True)
    path = f"frames/{name}"
    img.save(path)
    print(f"  -> {path}")
    return path

def img_to_array(img):
    """RGBA PIL Image -> numpy (h, w, 4) float [0,1]"""
    return np.array(img, dtype=np.float32) / 255.0

def array_to_img(arr):
    """numpy (h, w, 4) float [0,1] -> RGBA PIL Image"""
    arr = np.clip(arr, 0, 1) * 255.0
    return Image.fromarray(arr.astype(np.uint8), mode='RGBA')

def displace(img_arr, dx_map, dy_map):
    """
    对图像应用位移场。
    dx_map, dy_map: (h, w) 每个像素在 x/y 方向的位移量（像素）
    """
    h, w = img_arr.shape[:2]
    y_coords, x_coords = np.mgrid[0:h, 0:w].astype(np.float32)

    # 目标坐标 = 源坐标 + 位移
    src_x = x_coords + dx_map
    src_y = y_coords + dy_map

    # 用 scipy 的 map_coordinates 进行采样
    from scipy.ndimage import map_coordinates

    result = np.zeros_like(img_arr)
    for c in range(4):
        result[:, :, c] = map_coordinates(
            img_arr[:, :, c],
            [src_y.ravel(), src_x.ravel()],
            order=3,  # 三次插值
            mode='constant', cval=0.0
        ).reshape(h, w)

    return result

def vertical_gradient_mask(h, center_y, falloff):
    """生成垂直渐变权重 (h, 1) — 平滑过渡"""
    y = np.arange(h, dtype=np.float32)
    return np.clip((y - center_y) / falloff + 0.5, 0, 1).reshape(h, 1)

# ==================== 待机（呼吸） ====================
def make_idle_frames(pet):
    """2帧 — 轻微呼吸：纵向微拉伸+微缩"""
    arr = img_to_array(pet)
    h, w = arr.shape[:2]
    frames = []

    for i in range(2):
        phase = i * math.pi
        # 呼吸: 高度缩放 1.0 ± 2%
        scale = 1.0 + math.sin(phase) * 0.02
        # 纵向位移图: 从中心向上下拉伸
        y_coords, x_coords = np.mgrid[0:h, 0:w].astype(np.float32)
        center_y = h / 2.0
        dy_map = (y_coords - center_y) * (scale - 1.0)
        dx_map = np.zeros((h, w), dtype=np.float32)

        result = displace(arr, dx_map, dy_map)
        frames.append((f"idle_{i}.png", array_to_img(result)))
    return frames

# ==================== 走路 ====================
def make_walk_frames(pet):
    """4帧 — 下半身摇摆，上半身稳定，带弹跳"""
    arr = img_to_array(pet)
    h, w = arr.shape[:2]
    frames = []
    waist_y = int(h * 0.45)   # 腰线位置
    ankle_y = int(h * 0.85)   # 脚踝位置

    for i in range(4):
        phase = i * math.pi / 2  # 0, π/2, π, 3π/2

        # 下半身水平摇摆
        sway_amp = 10  # 摇摆幅度（像素）
        sway = math.sin(phase) * sway_amp

        # 垂直弹跳
        bounce = abs(math.cos(phase)) * 5

        # 构建位移场
        dx_map = np.zeros((h, w), dtype=np.float32)
        dy_map = np.zeros((h, w), dtype=np.float32)

        # 下半身: 从腰线向下，摇摆逐渐增强
        y_frac = np.arange(h, dtype=np.float32).reshape(h, 1)
        below_waist = np.clip((y_frac - waist_y) / max(ankle_y - waist_y, 1), 0, 1)
        sway_field = below_waist * sway
        dx_map += sway_field  # 广播到所有列

        # 垂直弹跳（全身）
        dy_map -= bounce

        result = displace(arr, dx_map, dy_map)
        frames.append((f"walk_{i}.png", array_to_img(result)))
    return frames

# ==================== 吃饭 ====================
def make_eat_frames(pet):
    """4帧 — 前倾+点头+咀嚼震动"""
    arr = img_to_array(pet)
    h, w = arr.shape[:2]
    frames = []
    neck_y = int(h * 0.35)

    for i in range(4):
        phase = i * math.pi / 2

        # 前倾角度（围绕底部旋转）：2~6°
        tilt_deg = 3 + math.sin(phase) * 3
        tilt_rad = math.radians(tilt_deg)

        # 咀嚼震动（高频小幅上下）
        chew = math.sin(phase * 2) * 2.5

        # 构建旋转+位移
        center_x, center_y = w / 2.0, h * 0.9  # 底部中心为旋转轴
        y_coords, x_coords = np.mgrid[0:h, 0:w].astype(np.float32)

        # 绕底部旋转: 上半部分前后摆动
        dx_map = (y_coords - center_y) * tilt_rad  # 旋转近似的水平位移
        dy_map = -(x_coords - center_x) * tilt_rad * 0.3  # 垂直补偿

        # 咀嚼震动
        dy_map -= chew

        result = displace(arr, dx_map, dy_map)
        frames.append((f"eat_{i}.png", array_to_img(result)))
    return frames

# ==================== 睡觉 ====================
def make_sleep_frames(pet):
    """3帧 — 压缩+呼吸+Zzz"""
    arr = img_to_array(pet)
    h, w = arr.shape[:2]
    frames = []

    for i in range(3):
        # 高度压缩到85%左右，模拟趴下
        squash = 0.85
        if i == 1:
            squash = 0.87  # 吸气的微涨

        new_h = int(h * squash)
        # 直接缩放
        squished = pet.resize((w, new_h), Image.LANCZOS)
        frame = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        # 底部对齐（趴在地上）
        frame.paste(squished, (0, h - new_h), squished)

        # 添加 Zzz 文字
        draw = ImageDraw.Draw(frame)
        zzz_y = int(h * 0.12)
        zzz_x = int(w * 0.55)
        # 使用默认字体
        try:
            font = ImageFont.truetype("arial.ttf", size=18)
        except:
            font = ImageFont.load_default()

        z_positions = [
            (zzz_x, zzz_y),
            (zzz_x + 16, zzz_y - 14),
            (zzz_x + 32, zzz_y - 28),
        ]
        for idx, (zx, zy) in enumerate(z_positions):
            alpha = 180 - idx * 40
            txt_color = (180, 200, 255, alpha)
            draw.text((zx, zy + i * 2), "z", fill=txt_color, font=font)

        frames.append((f"sleep_{i}.png", frame))
    return frames

# ==================== 被抓（拖拽） ====================
def make_grab_frames(pet):
    """2帧 — 两侧挤压 + 上提 + 微晃"""
    arr = img_to_array(pet)
    h, w = arr.shape[:2]
    frames = []

    for i in range(2):
        # 水平挤压 + 纵向拉伸
        pinch_x = 0.88
        stretch_y = 1.08
        new_w = int(w * pinch_x)
        new_h = int(h * stretch_y)

        squeezed = pet.resize((new_w, new_h), Image.LANCZOS)
        frame = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        lift = 12 - i * 3  # 拎起来
        rx = (w - new_w) // 2
        ry = (h - new_h) // 2 - lift
        frame.paste(squeezed, (rx, ry), squeezed)
        frames.append((f"grab_{i}.png", frame))
    return frames

# ==================== 主流程 ====================
def main():
    print("加载 pet.png ...")
    pet = load_pet()
    print(f"  尺寸: {pet.size}\n")

    all_frames = []

    print("=== Idle (呼吸) ===")
    all_frames.extend(make_idle_frames(pet))

    print("\n=== Walk (走路) ===")
    all_frames.extend(make_walk_frames(pet))

    print("\n=== Eat (吃饭) ===")
    all_frames.extend(make_eat_frames(pet))

    print("\n=== Sleep (睡觉) ===")
    all_frames.extend(make_sleep_frames(pet))

    print("\n=== Grab (被抓) ===")
    all_frames.extend(make_grab_frames(pet))

    print(f"\n=== 保存 {len(all_frames)} 帧 ===")
    for name, img in all_frames:
        save_frame(img, name)

    print("\n完成！")

if __name__ == "__main__":
    main()
