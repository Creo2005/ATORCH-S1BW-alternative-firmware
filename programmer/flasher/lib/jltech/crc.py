""" CRC calculation routine. Changed from jl-uboot-tool: the standard library is used instead of crcmod. """

from binascii import crc_hqx

__all__ = ['jl_crc16']


def jl_crc16(data, crc=0):
    return crc_hqx(bytes(data), crc)
