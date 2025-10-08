import numpy as np
from PIL import Image
import os

# --- Configuration ---
# !!! EDIT THIS LINE to point to one of your .raw files !!!
RAW_FILE_TO_TEST = "output_frames/100000-quant_optimized.raw"

WIDTH = 320
HEIGHT = 240
OUTPUT_FOLDER = "diagnostics"

def main():
    """
    Reads a single .raw file and saves it in four different interpretations
    to diagnose the correct color and byte order.
    """
    if not os.path.exists(RAW_FILE_TO_TEST):
        print(f"Error: Test file not found at '{RAW_FILE_TO_TEST}'")
        print("Please edit the RAW_FILE_TO_TEST variable in the script.")
        return

    if not os.path.exists(OUTPUT_FOLDER):
        os.makedirs(OUTPUT_FOLDER)

    with open(RAW_FILE_TO_TEST, 'rb') as f:
        data = f.read()

    print(f"--- Diagnosing format for {RAW_FILE_TO_TEST} ---")

    # --- Test 1: Big-Endian BGR ---
    try:
        arr_be = np.frombuffer(data, dtype='>H').reshape((HEIGHT, WIDTH))
        b_be = ((arr_be & 0xF800) >> 11) << 3
        g_be = ((arr_be & 0x07E0) >> 5) << 2
        r_be = (arr_be & 0x001F) << 3
        img_be_bgr = Image.fromarray(np.stack([r_be, g_be, b_be], axis=-1).astype(np.uint8), 'RGB')
        output_path = os.path.join(OUTPUT_FOLDER, "output_BigEndian_BGR.png")
        img_be_bgr.save(output_path)
        print(f"Saved: {output_path}")
    except Exception as e:
        print(f"Failed Big-Endian BGR: {e}")

    # --- Test 2: Big-Endian RGB ---
    try:
        arr_be = np.frombuffer(data, dtype='>H').reshape((HEIGHT, WIDTH))
        r_be = ((arr_be & 0xF800) >> 11) << 3
        g_be = ((arr_be & 0x07E0) >> 5) << 2
        b_be = (arr_be & 0x001F) << 3
        img_be_rgb = Image.fromarray(np.stack([r_be, g_be, b_be], axis=-1).astype(np.uint8), 'RGB')
        output_path = os.path.join(OUTPUT_FOLDER, "output_BigEndian_RGB.png")
        img_be_rgb.save(output_path)
        print(f"Saved: {output_path}")
    except Exception as e:
        print(f"Failed Big-Endian RGB: {e}")

    # --- Test 3: Little-Endian BGR ---
    try:
        arr_le = np.frombuffer(data, dtype='<H').reshape((HEIGHT, WIDTH))
        b_le = ((arr_le & 0xF800) >> 11) << 3
        g_le = ((arr_le & 0x07E0) >> 5) << 2
        r_le = (arr_le & 0x001F) << 3
        img_le_bgr = Image.fromarray(np.stack([r_le, g_le, b_le], axis=-1).astype(np.uint8), 'RGB')
        output_path = os.path.join(OUTPUT_FOLDER, "output_LittleEndian_BGR.png")
        img_le_bgr.save(output_path)
        print(f"Saved: {output_path}")
    except Exception as e:
        print(f"Failed Little-Endian BGR: {e}")
        
    # --- Test 4: Little-Endian RGB ---
    try:
        arr_le = np.frombuffer(data, dtype='<H').reshape((HEIGHT, WIDTH))
        r_le = ((arr_le & 0xF800) >> 11) << 3
        g_le = ((arr_le & 0x07E0) >> 5) << 2
        b_le = (arr_le & 0x001F) << 3
        img_le_rgb = Image.fromarray(np.stack([r_le, g_le, b_le], axis=-1).astype(np.uint8), 'RGB')
        output_path = os.path.join(OUTPUT_FOLDER, "output_LittleEndian_RGB.png")
        img_le_rgb.save(output_path)
        print(f"Saved: {output_path}")
    except Exception as e:
        print(f"Failed Little-Endian RGB: {e}")
        
    print("\n--- Diagnosis Complete ---")
    print(f"Check the 'diagnostics' folder for the 4 output images.")

if __name__ == "__main__":
    main()
