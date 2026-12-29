--!strict
--@library
-- WoG 30 writes these binary32 values into the three skill tables.
-- Rounding to integer percentages changes damage at integral boundaries.
return {
    armorer = {0x3DCCCCCD, 0x3E199998, 0x3E4CCCCC},
    magic = {0x3DCCCCCD, 0x3E4CCCCC, 0x3E999999},
}
