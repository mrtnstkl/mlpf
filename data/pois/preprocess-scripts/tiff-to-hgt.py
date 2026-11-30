from osgeo import gdal, osr
import numpy as np
import argparse
import os

i16_min, i16_max = -32768, 32767


def write_array_as_srtm(array, srtm_path):
    array = array.astype('>i2')  # '>i2' is the format code for big-endian 16-bit integers
    # Write the array to a binary file
    with open(srtm_path, 'wb') as file:
        file.write(array.tobytes())

def open_tiff(tiff_path):
    tiff_ds = gdal.Open(tiff_path)
    tiff_arr = tiff_ds.GetRasterBand(1).ReadAsArray()
    # Verify square shape
    tiff_h, tiff_w = tiff_arr.shape
    if tiff_h != tiff_w:
        raise ValueError("The GeoTIFF is not square.")
    # Verify CRS is wgs84
    tiff_ref = osr.SpatialReference(wkt=tiff_ds.GetProjection())
    if (tiff_ref.GetAttrValue('AUTHORITY', 1) != '4326'):
        raise ValueError('tiff CRS is not wgs84')
    return tiff_ds

def resample_srtm(srtm_ds, tiff_ds):
    tiff_h, tiff_w = tiff_ds.GetRasterBand(1).ReadAsArray().shape
    srtm_resample_options = gdal.WarpOptions(
        width=tiff_w, height=tiff_h, resampleAlg=gdal.GRA_Bilinear,
        srcSRS=srtm_ds.GetProjection(), dstSRS=tiff_ds.GetProjection())
    srtm_resampled_ds = gdal.Warp('/vsimem/srtmresam', srtm_ds, options=srtm_resample_options)
    return srtm_resampled_ds

def overlay_srtm_and_tiff(srtm_ds, tiff_ds):
    tiff_arr = tiff_ds.GetRasterBand(1).ReadAsArray()
    srtm_arr = srtm_ds.GetRasterBand(1).ReadAsArray()
    mask = tiff_arr < 0
    combined_arr = np.where(mask, srtm_arr, tiff_arr)
    return combined_arr


def main():
    parser = argparse.ArgumentParser(description='Converts square tiff files to hgt')
    parser.add_argument('srtm_folder', type=str, help='folder with srtm files for filling data voids')
    parser.add_argument('output_folder', type=str, help='folder to place the output files in')
    parser.add_argument('input', type=str, nargs='+', help='the input tiff files')
    args = parser.parse_args()
    print(len(args.input), 'tiff files will be converted to hgt')
    for tiff_path in args.input:
        tiff_filename = os.path.basename(tiff_path)  # filename with extension
        filename = os.path.splitext(tiff_filename)[0]  # filename without extension
        print('Converting', tiff_path)
        # Open tiff file
        tiff_ds = open_tiff(tiff_path)
        # Open srtm file
        srtm_filepath = args.srtm_folder + '/' + filename + '.hgt'
        srtm_ds = gdal.Open(srtm_filepath)
        # Scale srtm to match tiff
        srtm_resampled_ds = resample_srtm(srtm_ds, tiff_ds)
        # Overlay srtm and tiff
        combined_arr = overlay_srtm_and_tiff(srtm_resampled_ds, tiff_ds)
        # Write the array to a binary file
        out_filepath = args.output_folder + '/' + filename + '.hgt'
        write_array_as_srtm(combined_arr, out_filepath)
        # Close datasets
        tiff_ds = None
        srtm_ds = None
        srtm_resampled_ds = None
    print('Done')

if __name__ == '__main__':
    main()