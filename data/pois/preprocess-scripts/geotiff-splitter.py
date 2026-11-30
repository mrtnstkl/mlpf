import argparse
from builtins import int

from osgeo import gdal
from osgeo import osr


def convert_wgs_to_mgi(lon, lat):
    # Create a spatial reference object for WGS84
    src_srs = osr.SpatialReference()
    src_srs.ImportFromEPSG(4326)  # WGS84
    # Create a spatial reference object for MGI_Austria_Lambert
    dst_srs = osr.SpatialReference()
    dst_srs.ImportFromEPSG(31287)  # MGI_Austria_Lambert
    # Create a coordinate transformation
    coord_transform = osr.CoordinateTransformation(src_srs, dst_srs)
    # Transform the coordinates
    x, y, z = coord_transform.TransformPoint(lat, lon)
    return y, x


def get_hgt_filename(lat, lon, suffix = '.hgt'):
    # Determine latitude prefix and format latitude
    lat_prefix = 'N' if lat >= 0 else 'S'
    lat_str = f"{abs(lat):02d}"
    # Determine longitude prefix and format longitude
    lon_prefix = 'E' if lon >= 0 else 'W'
    lon_str = f"{abs(lon):03d}"
    # Combine to form HGT file name
    return f"{lat_prefix}{lat_str}{lon_prefix}{lon_str}" + suffix


def main():
    parser = argparse.ArgumentParser(description='Splits a geotiff into 1° quadrants')
    parser.add_argument('input', type=str, help='the input geotiff file with Austria Lambert as CRS')
    parser.add_argument('min_lat', type=int)
    parser.add_argument('max_lat', type=int)
    parser.add_argument('min_lon', type=int)
    parser.add_argument('max_lon', type=int)
    parser.add_argument('output_dimensions', type=int, help='the dimensions that the outputs will be warped to')
    parser.add_argument('output_dir', type=str, nargs='?', default=".")
    args = parser.parse_args()
    # Ensure min is smaller than max
    if not(args.min_lat < args.max_lat and args.min_lon < args.max_lon):
        raise ValueError('min must be smaller than max')

    # Open the source file
    source_ds = gdal.Open(args.input)
    source_ref = osr.SpatialReference(wkt=source_ds.GetProjection())
    if (source_ref.GetAttrValue('AUTHORITY', 1) != '4326'):
        raise ValueError('source CRS is not wgs84')
    print('source opened')

    # Loop over quadrants
    lats = range(args.min_lat, args.max_lat)
    lons = range(args.min_lon, args.max_lon)
    print('The input file will be split into', len(lats) * len(lons), 'quadrant(s)')
    for lat in lats:
        for lon in lons:
            hgt_name = get_hgt_filename(lat, lon, '')
            print('Processing quadrant', hgt_name)
            uly, ulx = lat + 1, lon  # upper left corner
            lry, lrx = lat, lon + 1  # lower right corner
            # crop to quadrant
            ds = gdal.Translate(args.output_dir + '/temp.tif', source_ds, format='GTiff', projWin=[ulx, uly, lrx, lry])
            # warp to target dimensions
            warp_options = gdal.WarpOptions(width=args.output_dimensions, height=args.output_dimensions, format='GTiff', resampleAlg='bilinear')
            gdal.Warp(args.output_dir + '/' + hgt_name + '.tif', ds, options=warp_options)
    print('Done')


if __name__ == '__main__':
    main()
