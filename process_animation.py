"""
完整动画处理管线
用法: python process_animation.py <视频文件> <输出前缀>
示例: python process_animation.py "点击动作2.mp4" click2
"""
import sys, os, cv2
import numpy as np
from rembg import remove, new_session
from PIL import Image, ImageFilter
from collections import deque
from scipy.ndimage import label

# 裁切区域：基于 1920x872 原始视频宠物位置 (1040,274)-(1666,783)
# 其他分辨率按比例缩放
REF_W, REF_H = 1920, 872
REF_CROP = (1040, 274, 1666, 783)  # 宠物包围盒（无 padding）
PAD = 0.10

def get_crop(frame_w, frame_h):
    sx = frame_w / REF_W; sy = frame_h / REF_H
    x0 = int(REF_CROP[0] * sx); y0 = int(REF_CROP[1] * sy)
    x1 = int(REF_CROP[2] * sx); y1 = int(REF_CROP[3] * sy)
    pw = int((x1-x0) * PAD); ph = int((y1-y0) * PAD)
    return (max(0,x0-pw), max(0,y0-ph), min(frame_w,x1+pw), min(frame_h,y1+ph))
CANVAS, PET_H = 500, 400

def compute_bg(raw_frames, crop):
    """中值背景"""
    imgs = [np.array(Image.open(f).convert('RGB').crop(crop)).astype(np.float32)
            for f in sorted(raw_frames)]
    return np.median(np.stack(imgs), axis=0).astype(np.uint8)

def clean_pockets(arr, bg_img, img_raw):
    """isnet + 背景差 + 泛洪口袋清除"""
    h, w = arr.shape[:2]
    base_alpha = arr[:,:,3]
    diff = np.abs(img_raw.astype(np.float32) - bg_img.astype(np.float32)).max(axis=2)
    suspicious = (base_alpha > 20) & (diff < 15)

    passable = (base_alpha < 15) | suspicious
    visited = np.zeros((h,w),bool); q = deque()
    for x in range(w):
        if passable[0,x]: q.append((0,x)); visited[0,x]=True
        if passable[h-1,x]: q.append((h-1,x)); visited[h-1,x]=True
    for y in range(h):
        if passable[y,0]: q.append((y,0)); visited[y,0]=True
        if passable[y,w-1]: q.append((y,w-1)); visited[y,w-1]=True
    while q:
        y,x = q.popleft()
        for ny,nx in [(y-1,x),(y+1,x),(y,x-1),(y,x+1)]:
            if 0<=ny<h and 0<=nx<w and not visited[ny,nx] and passable[ny,nx]:
                visited[ny,nx]=True; q.append((ny,nx))
    arr[visited & suspicious, 3] = 0

def match_color(arr, ref_full):
    """LAB 直方图匹配到走路帧颜色"""
    mask = arr[:,:,3] > 30
    if mask.sum() == 0: return
    h, w = arr.shape[:2]
    ref = np.array(Image.fromarray(ref_full).resize((w, h), Image.LANCZOS))
    ref_mask = ref[:,:,3] > 30
    if ref_mask.sum() == 0: return
    src_lab = cv2.cvtColor(arr[:,:,:3], cv2.COLOR_RGB2LAB).reshape(-1,3)
    ref_lab = cv2.cvtColor(ref[:,:,:3], cv2.COLOR_RGB2LAB).reshape(-1,3)
    src_pix = src_lab[mask.ravel()]; ref_pix = ref_lab[ref_mask.ravel()]
    result = src_lab.copy()
    for c in range(3):
        sv = src_pix[:,c]; rv = ref_pix[:,c]
        ss = np.sort(sv); rs = np.sort(rv)
        full_cdf = np.searchsorted(ss, src_lab[:,c]) / len(sv)
        result[:,c] = np.interp(full_cdf, np.linspace(0,1,len(rv)), rs)
    arr[:,:,:3] = cv2.cvtColor(result.reshape(h,w,3).astype(np.uint8), cv2.COLOR_LAB2RGB)

def process_video(video_path, prefix):
    print(f'处理: {video_path} -> {prefix}')

    # 提取所有帧
    cap = cv2.VideoCapture(video_path)
    total = int(cap.get(cv2.CAP_PROP_FRAME_COUNT))
    raw_dir = f'frames_{prefix}_raw'
    os.makedirs(raw_dir, exist_ok=True)
    raw_files = []
    for i in range(total):
        ret, frame = cap.read()
        if not ret: break
        p = f'{raw_dir}/frame_{i:04d}.png'
        cv2.imwrite(p, frame)
        raw_files.append(p)
    cap.release()
    print(f'  提取 {len(raw_files)} 帧')

    # 确定裁切区域
    first_img = Image.open(raw_files[0])
    crop = get_crop(first_img.width, first_img.height)
    print(f'  分辨率: {first_img.width}x{first_img.height}, 裁切: {crop}')

    # 中值背景
    print('  计算背景...')
    bg = compute_bg(raw_files, crop)

    # 加载走路帧颜色参考
    ref_img = np.array(Image.open('frames/walk_0.png').convert('RGBA'))

    # rembg + 处理
    session = new_session('isnet-general-use')
    pets = []
    for i, rf in enumerate(raw_files):
        print(f'  [{i+1}/{len(raw_files)}]', end=' ', flush=True)
        img = Image.open(rf).convert('RGBA')
        cropped = img.crop(crop)
        out = remove(cropped, session=session)
        arr = np.array(out)
        img_raw = np.array(img.crop(crop).convert('RGB'))

        # 口袋清除
        clean_pockets(arr, bg, img_raw)

        # 颜色匹配
        alpha_backup = arr[:,:,3].copy()
        match_color(arr, ref_img)
        arr[:,:,3] = alpha_backup

        # 锐化
        rgb = Image.fromarray(arr[:,:,:3], 'RGB')
        sharp = rgb.filter(ImageFilter.UnsharpMask(radius=1.5, percent=20, threshold=3))
        arr[:,:,:3] = np.array(sharp)

        # 归一化
        ys,xs = np.where(arr[:,:,3] > 30)
        if len(ys) > 0:
            x0,y0,x1,y1 = xs.min(),ys.min(),xs.max()+1,ys.max()+1
            pet = Image.fromarray(arr,'RGBA').crop((x0,y0,x1,y1))
            s = PET_H / pet.height
            pet = pet.resize((int(pet.width*s), int(pet.height*s)), Image.LANCZOS)
            pets.append(pet)
            print('OK')
        else:
            pets.append(None); print('EMPTY')

    # 统一定位
    valid = [p for p in pets if p]
    if not valid: return print('错误：无有效帧')
    max_w = max(p.width for p in valid)

    for f in os.listdir('frames'):
        if f.startswith(f'{prefix}_'): os.remove(f'frames/{f}')

    for i, pet in enumerate(pets):
        if pet is None: continue
        frame = Image.new('RGBA', (max_w, PET_H), (0,0,0,0))
        frame.paste(pet, ((max_w-pet.width)//2, 0), pet)
        canvas = Image.new('RGBA', (CANVAS, CANVAS), (0,0,0,0))
        canvas.paste(frame, ((CANVAS-max_w)//2, (CANVAS-PET_H)//2), frame)
        canvas.save(f'frames/{prefix}_{i}.png')

    import shutil; shutil.rmtree(raw_dir)
    print(f'完成: frames/{prefix}_*.png ({len(pets)} 帧)')

if __name__ == '__main__':
    if len(sys.argv) < 3:
        print('用法: python process_animation.py <视频文件> <输出前缀>')
        sys.exit(1)
    process_video(sys.argv[1], sys.argv[2])
