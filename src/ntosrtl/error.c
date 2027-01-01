#include "error.h"

#define ERROR_SUCCESS 0
#define ERROR_INVALID_PARAMETER 87
#define ERROR_NO_MORE_ITEMS 259
#define ERROR_MR_MID_NOT_FOUND 317
#define ERROR_IO_PENDING 997

typedef struct _RTL_STATUS_RUN {
    ULONG Base;
    USHORT Count;
    USHORT CodeSize;
} RTL_STATUS_RUN;

// Each run supplies the first NTSTATUS, number of entries, words per DOS error, and error codes.
// Double-word errors are stored low word first, even on this big-endian target.
#define DOS32(Value) ((Value) & 0xffff), ((Value) >> 16)
// clang-format off
#define STATUS_RUNS(RUN)                                                                                \
    RUN(STATUS_SUCCESS, 1, 1, ERROR_SUCCESS)                                                            \
    RUN(STATUS_PENDING, 1, 1, ERROR_IO_PENDING)                                                         \
    RUN(0x00000105, 3, 1, 234, 1300, 1301)                                                              \
    RUN(0x0000010C, 2, 1, 1022, 1302)                                                                   \
    RUN(0x40000002, 1, 1, 87)                                                                           \
    RUN(0x40000006, 1, 1, 1303)                                                                         \
    RUN(0x40000008, 2, 1, 1120, 1014)                                                                   \
    RUN(0x4000000C, 2, 1, 1121, 1304)                                                                   \
    RUN(0x40020056, 1, 1, 1824)                                                                         \
    RUN(0x400200AF, 1, 1, 1913)                                                                         \
    RUN(0x80000001, 6, 2, DOS32(0x80000001), DOS32(998), DOS32(0x80000003), DOS32(0x80000004),          \
        DOS32(234), DOS32(18))                                                                          \
    RUN(0x8000000B, 1, 1, 1391)                                                                         \
    RUN(0x8000000D, 10, 1, 299, 28, 21, 21, 170, 259, 254, 255, 255, 1110)                              \
    RUN(STATUS_NO_MORE_ENTRIES, 6, 1, ERROR_NO_MORE_ITEMS, 1101, 1110, 1111, 1100, 1102)                \
    RUN(0x80000021, 2, 1, 1103, 1104)                                                                   \
    RUN(0x80000025, 1, 1, 2402)                                                                         \
    RUN(0x80000288, 2, 1, 1165, 1166)                                                                   \
    RUN(0x80090300, 18, 1, 1450, 6, 1, 53, 1359, 1364, 288, 1364, 87, 87, 50, 1368, 1326, 87, 1312, 5,  \
        5, 1311)                                                                                        \
    RUN(0x80090316, 1, 1, 1364)                                                                         \
    RUN(0x80090318, 1, 1, 1784)                                                                         \
    RUN(0x80090320, 3, 1, 87, 122, 1396)                                                                \
    RUN(0x80090325, 5, 1, 1790, 87, 87, 1330, 6000)                                                     \
    RUN(0x80090330, 2, 1, 6001, 1)                                                                      \
    RUN(STATUS_UNSUCCESSFUL, 11, 1, 31, 1, 87, 24, 998, 999, 1454, 6, 1001, 193, 87)                    \
    RUN(STATUS_INVALID_PARAMETER, 26, 2, DOS32(ERROR_INVALID_PARAMETER), DOS32(2), DOS32(2), DOS32(1),  \
        DOS32(38), DOS32(34), DOS32(21),                                                                \
        DOS32(1785), DOS32(27), DOS32(234), DOS32(8), DOS32(487), DOS32(487), DOS32(87), DOS32(87),     \
        DOS32(1), DOS32(0xC000001D), DOS32(5), DOS32(5), DOS32(193), DOS32(5), DOS32(5), DOS32(122),    \
        DOS32(6), DOS32(0xC0000025), DOS32(0xC0000026))                                                 \
    RUN(0xC000002A, 4, 2, DOS32(158), DOS32(0xC000002B), DOS32(487), DOS32(487))                        \
    RUN(0xC0000030, 1, 1, 87)                                                                           \
    RUN(0xC0000032, 4, 1, 1393, 123, 2, 183)                                                            \
    RUN(0xC0000037, 1, 1, 6)                                                                            \
    RUN(0xC0000039, 113, 2, DOS32(161), DOS32(3), DOS32(161), DOS32(1117), DOS32(1117), DOS32(23),      \
        DOS32(23), DOS32(8), DOS32(5), DOS32(6), DOS32(32), DOS32(1816), DOS32(87), DOS32(288),         \
        DOS32(298), DOS32(87), DOS32(87), DOS32(156), DOS32(5), DOS32(87), DOS32(87), DOS32(87),        \
        DOS32(282), DOS32(255), DOS32(1392), DOS32(1392), DOS32(1392), DOS32(33), DOS32(33), DOS32(5),  \
        DOS32(50), DOS32(1305), DOS32(1306), DOS32(1307), DOS32(1308), DOS32(1309), DOS32(1310),        \
        DOS32(1311), DOS32(1312), DOS32(1313), DOS32(1314), DOS32(1315), DOS32(1316), DOS32(1317),      \
        DOS32(1318), DOS32(1319), DOS32(1320), DOS32(1321), DOS32(1322), DOS32(86), DOS32(1324),        \
        DOS32(1325), DOS32(1326), DOS32(1327), DOS32(1328), DOS32(1329), DOS32(1330), DOS32(1331),      \
        DOS32(1332), DOS32(1333), DOS32(1334), DOS32(1335), DOS32(1336), DOS32(1337), DOS32(1338),      \
        DOS32(127), DOS32(193), DOS32(1008), DOS32(1340), DOS32(158), DOS32(112), DOS32(1341),          \
        DOS32(1342), DOS32(68), DOS32(259), DOS32(1343), DOS32(259), DOS32(154), DOS32(14),             \
        DOS32(487), DOS32(1812), DOS32(1813), DOS32(1814), DOS32(0xC000008C), DOS32(0xC000008D),        \
        DOS32(0xC000008E), DOS32(0xC000008F), DOS32(0xC0000090), DOS32(0xC0000091), DOS32(0xC0000092),  \
        DOS32(0xC0000093), DOS32(0xC0000094), DOS32(534), DOS32(0xC0000096), DOS32(8), DOS32(1006),     \
        DOS32(1344), DOS32(1450), DOS32(3), DOS32(23), DOS32(1167), DOS32(21), DOS32(487), DOS32(487),  \
        DOS32(1453), DOS32(19), DOS32(21), DOS32(1345), DOS32(1346), DOS32(1347), DOS32(1348),          \
        DOS32(1349), DOS32(87))                                                                         \
    RUN(0xC00000AB, 12, 1, 231, 231, 230, 231, 1, 233, 232, 535, 536, 230, 121, 38)                     \
    RUN(0xC00000BA, 25, 1, 5, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67,   \
        68, 69, 70, 71, 72, 88)                                                                         \
    RUN(0xC00000D4, 4, 1, 17, 5, 240, 1350)                                                             \
    RUN(0xC00000D9, 2, 1, 232, 1351)                                                                    \
    RUN(0xC00000DC, 13, 1, 1352, 1353, 1354, 1355, 1356, 1357, 300, 301, 1358, 1359, 1360, 1361, 1784)  \
    RUN(0xC00000ED, 15, 1, 1362, 1363, 87, 87, 87, 87, 87, 87, 87, 87, 87, 87, 87, 87, 3)               \
    RUN(0xC00000FD, 2, 1, 1001, 1364)                                                                   \
    RUN(0xC0000100, 12, 1, 203, 145, 1392, 267, 1365, 1366, 206, 2401, 2404, 317, 5, 1367)              \
    RUN(0xC000010D, 2, 1, 1368, 1056)                                                                   \
    RUN(0xC0000117, 1, 1, 1444)                                                                         \
    RUN(0xC000011E, 11, 1, 1006, 4, 995, 5, 1210, 5, 1371, 1372, 1373, 1374, 6)                         \
    RUN(0xC000012B, 1, 1, 1375)                                                                         \
    RUN(0xC000012D, 1, 1, 1455)                                                                         \
    RUN(0xC0000130, 1, 1, 193)                                                                          \
    RUN(0xC0000133, 1, 1, 1398)                                                                         \
    RUN(0xC0000135, 1, 1, 126)                                                                          \
    RUN(0xC0000138, 2, 1, 182, 127)                                                                     \
    RUN(0xC000013B, 8, 1, 64, 64, 51, 59, 59, 59, 59, 1114)                                             \
    RUN(0xC0000148, 2, 1, 124, 86)                                                                      \
    RUN(0xC000014B, 3, 1, 109, 1009, 1016)                                                              \
    RUN(0xC000014F, 15, 1, 1005, 1118, 1376, 1377, 1378, 1379, 1380, 1381, 1382, 1383, 1007, 1384,      \
        1385, 1017, 1386)                                                                               \
    RUN(0xC0000162, 1, 1, 1113)                                                                         \
    RUN(0xC0000169, 4, 1, 1126, 1127, 1128, 1119)                                                       \
    RUN(0xC0000172, 7, 1, 1105, 1106, 1107, 1108, 1109, 1129, 1112)                                     \
    RUN(0xC000017A, 13, 1, 1387, 1388, 1018, 1019, 1389, 1390, 1020, 1021, 87, 1117, 22, 1117, 1117)    \
    RUN(0xC0000188, 9, 1, 1502, 19, 1786, 1787, 1788, 1789, 1500, 1501, 1790)                           \
    RUN(0xC0000192, 10, 1, 1792, 1793, 1131, 1219, 1220, 1503, 1807, 1808, 1809, 1810)                  \
    RUN(0xC0000202, 2, 1, 1394, 59)                                                                     \
    RUN(0xC0000203, 21, 1, 59, 1815, 1130, 1784, 1214, 1214, 68, 52, 64, 64, 64, 68, 59, 59, 59, 59,    \
        59, 59, 59, 50, 50)                                                                             \
    RUN(0xC000021C, 1, 1, 6118)                                                                         \
    RUN(0xC0000220, 2, 1, 1132, 193)                                                                    \
    RUN(0xC0000224, 2, 1, 1907, 1168)                                                                   \
    RUN(0xC000022A, 2, 2, DOS32(0xC000022A), DOS32(0xC000022B))                                         \
    RUN(0xC000022D, 1, 1, 1237)                                                                         \
    RUN(0xC0000230, 1, 1, 1170)                                                                         \
    RUN(0xC0000233, 15, 1, 1908, 1909, 6, 1225, 1226, 1227, 1228, 1229, 1230, 1231, 1232, 1233, 1234,   \
        1235, 1236)                                                                                     \
    RUN(0xC0000243, 1, 1, 1224)                                                                         \
    RUN(0xC0000246, 4, 1, 1238, 1239, 1240, 193)                                                        \
    RUN(0xC0000253, 1, 1, 1359)                                                                         \
    RUN(0xC0000257, 1, 1, 1232)                                                                         \
    RUN(0xC0000259, 1, 1, 1395)                                                                         \
    RUN(0xC000025E, 1, 1, 1058)                                                                         \
    RUN(0xC0000262, 4, 1, 182, 127, 288, 1142)                                                          \
    RUN(0xC0000267, 1, 1, 4350)                                                                         \
    RUN(0xC000026C, 3, 1, 2001, 1201, 21)                                                               \
    RUN(0xC0000272, 1, 1, 1169)                                                                         \
    RUN(0xC0000275, 5, 1, 4390, 4393, 4394, 4392, 1920)                                                 \
    RUN(0xC0000280, 2, 1, 1921, 161)                                                                    \
    RUN(0xC0000283, 5, 1, 1160, 1161, 1162, 1163, 1164)                                                 \
    RUN(0xC000028A, 2, 1, 5, 5)                                                                         \
    RUN(0xC000028D, 7, 1, 5, 5, 5, 5, 6007, 6008, 6002)                                                 \
    RUN(0xC000029C, 1, 1, 1)                                                                            \
    RUN(0xC00002B2, 1, 1, 4391)                                                                         \
    RUN(0xC00002B6, 1, 1, 1617)                                                                         \
    RUN(0xC00002C3, 1, 1, 1397)                                                                         \
    RUN(0xC00002C5, 1, 1, 998)                                                                          \
    RUN(0xC00002CA, 1, 1, 4328)                                                                         \
    RUN(0xC00002CC, 1, 1, 1251)                                                                         \
    RUN(0xC00002EA, 1, 1, 82)                                                                           \
    RUN(0xC0020001, 29, 1, 1700, 1701, 6, 1703, 1704, 1705, 1706, 1707, 1708, 1709, 1710, 1711, 1712,   \
        1713, 1714, 1715, 1716, 1717, 1718, 1719, 1720, 1721, 1722, 1723, 1724, 1725, 1726, 1727,       \
        1728)                                                                                           \
    RUN(0xC002001F, 1, 1, 1730)                                                                         \
    RUN(0xC0020021, 6, 1, 1732, 1733, 1734, 1735, 1736, 1737)                                           \
    RUN(0xC0020028, 38, 1, 1739, 1740, 1741, 1742, 1743, 1744, 1745, 1746, 1747, 1748, 1749, 1750,      \
        1751, 1752, 1753, 1754, 1755, 1756, 1757, 1758, 1759, 1760, 1761, 1762, 1763, 1764, 1765,       \
        1766, 1767, 1768, 1769, 1770, 1771, 1791, 1806, 1898, 1899, 1900)                               \
    RUN(0xC002004F, 7, 1, 1817, 1818, 1819, 1820, 1821, 1822, 1823)                                     \
    RUN(0xC0020057, 2, 1, 1825, 1826)                                                                   \
    RUN(0xC0020062, 2, 1, 1914, 1915)                                                                   \
    RUN(0xC0030001, 12, 1, 1772, 1773, 1774, 6, 6, 1777, 1778, 1779, 1780, 1781, 1782, 1783)            \
    RUN(0xC0030059, 4, 1, 1827, 1828, 1829, 1830)                                                       \
    RUN(0xC003005E, 4, 1, 1832, 1916, 1917, 1918)                                                       \
    RUN(0xC0050003, 2, 1, 1117, 1110)                                                                   \
    RUN(0xC0980001, 2, 1, 55, 55)                                                                       \
    RUN(0xC0980008, 1, 1, 55)                                                                           \
    RUN(0xFFFFFFFF, 1, 1, 0)

// clang-format on
#define ERROR_WORDS(Base, Count, CodeSize, ...) __VA_ARGS__,
const USHORT RtlpStatusTable[] = {
    STATUS_RUNS(ERROR_WORDS)
    0
};

#define ERROR_RUN(Base, Count, CodeSize, ...) {Base, Count, CodeSize},
const RTL_STATUS_RUN RtlpRunTable[] = {
    STATUS_RUNS(ERROR_RUN)
    {0, 0, 0}
};

ULONG RtlNtStatusToDosError(NTSTATUS Status) {
    LONG i;
    const RTL_STATUS_RUN* Run = RtlpRunTable;
    ULONG Offset;
    ULONG Index;

    // Customer-defined codes pass through. Win32 HRESULTs carry their error in the low word.
    if (Status & 0x20000000) {
        return Status;
    }
    if ((Status & 0xffff0000) == 0x80070000) {
        return Status & 0xffff;
    }
    if ((Status & 0xf0000000) == 0xd0000000) {
        Status &= ~0x30000000;
    }

    // The all-ones sentinel sorts above every remaining status.
    for (i = 0, Offset = 0; i < (LONG)(sizeof(RtlpRunTable) / sizeof(RtlpRunTable[0])); i++, Run++) {
        if ((ULONG)Status < Run[1].Base) {
            goto lookup;
        }
        Offset += Run->Count * Run->CodeSize;
    }
    // The sentinel makes this path unreachable. The original branches to the
    // 0xC001 check below, while the compiler emits a second fallback return here.
    return ERROR_MR_MID_NOT_FOUND;

lookup:
    Index = (ULONG)Status - RtlpRunTable[i].Base;
    if (Index >= RtlpRunTable[i].Count) {
        if ((Status & 0xffff0000) == 0xc0010000) {
            return Status & 0xffff;
        }
        return ERROR_MR_MID_NOT_FOUND;
    }

    Offset += RtlpRunTable[i].CodeSize * Index;
    if (RtlpRunTable[i].CodeSize == 1) {
        return RtlpStatusTable[Offset];
    }
    return ((ULONG)RtlpStatusTable[Offset + 1] << 16) | RtlpStatusTable[Offset];
}
