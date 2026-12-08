static const char *const IC_SUN[16] = {
  ".......YY.......", ".......YY.......", "..Y..........Y..", "...Y........Y...",
  "......KKKK......", ".....KOOOOK.....", "....KOOOOOOK....", "YY..KOOOOOOK..YY",
  "YY..KOOOOOOK..YY", "....KOOOOOOK....", ".....KOOOOK.....", "......KKKK......",
  "...Y........Y...", "..Y..........Y..", ".......YY.......", ".......YY......."};
static const char *const IC_MOON[16] = {
  "................", "................", "......K.........", "....KKYK........",
  "...KYYK.........", "..KYYYK.........", "..KYYYK.........", ".KYYYYK.........",
  ".KYYYYYK........", ".KYYYYYYK.......", "..KYYYYYYKKK....", "..KYYYYYYYYYK...",
  "...KYYYYYYYK....", "....KKYYYKK.....", "......KKK.......", "................"};
static const char *const IC_PARTLY[16] = {
  ".....YY.........", ".YY.....YY......", "....KKK.........", "...KOOOK........",
  "..KOOOOOKYY.....", "YYKOOOOOKYY.....", "YY.KOOOK........", "....KKK.KKKK....",
  ".YY....KCCCCK...", ".....YKKCCCCKKK.", ".....KCCCCCCCCCK", "....KCCCCCCCCCCC",
  "....KCCCCCCCCCCC", "....KDCCCCCCCCCC", ".....KDDDDDDDDDD", "......KKKKKKKKKK"};
static const char *const IC_PARTLYN[16] = {
  "................", "....K...........", "...KYK..........", "..KYYK..........",
  ".KYYYK..........", ".KYYYK..........", ".KYYYYKK........", "..KYYYYYKKKK....",
  "...KYYYKCCCCK...", "....KKKKCCCCKKK.", ".....KCCCCCCCCCK", "....KCCCCCCCCCCC",
  "....KCCCCCCCCCCC", "....KDCCCCCCCCCC", ".....KDDDDDDDDDD", "......KKKKKKKKKK"};
static const char *const IC_CLOUD[16] = {
  "................", "................", "................", "................",
  "......KKKK......", ".....KCCCCK.....", "....KCCCCCCKKK..", "...KKCCCCCCCCCK.",
  "..KCCCCCCCCCCCCK", ".KCCCCCCCCCCCCCC", ".KCCCCCCCCCCCCCD", ".KCCCCCCCCCCCCCK",
  ".KDDDDDDDDDDDDDK", "..KKKKKKKKKKKKK.", "................", "................"};
static const char *const IC_OVERCAST[16] = {
  "...........KK...", "..........KGGK..", ".........KGGGGKK", ".......KKGGGGGGG",
  "......KGGGGGGGGG", "......KGGGGGGGGG", ".....KKKKGGGGGGG", "....KCCCCKHHHHHH",
  "...KCCCCCCKKKKKK", "..KKCCCCCCCCCK..", ".KCCCCCCCCCCCK..", "KCCCCCCCCCCCCDK.",
  "KDCCCCCCCCCCCK..", ".KDDDDDDDDDDDK..", "..KKKKKKKKKKK...", "................"};
static const char *const IC_RAIN[16] = {
  "................", "......KKKK......", ".....KGGGGK.....", "....KGGGGGGKKK..",
  "...KKGGGGGGGGGK.", "..KGGGGGGGGGGGGK", ".KGGGGGGGGGGGGGG", ".KGGGGGGGGGGGGGH",
  ".KGGGGGGGGGGGGGK", ".KHHHHHHHHHHHHHK", "..KKKKKKKKKKKKK.", "................",
  "....B...B...B...", "....B...B...B...", "......B...B.....", "......B...B....."};
static const char *const IC_SNOW[16] = {
  "................", "......KKKK......", ".....KCCCCK.....", "....KCCCCCCKKK..",
  "...KKCCCCCCCCCK.", "..KCCCCCCCCCCCCK", ".KCCCCCCCCCCCCCC", ".KCCCCCCCCCCCCCD",
  ".KCCCCCCCCCCCCCK", ".KDDDDDDDDDDDDDK", "..KKKKKKKKKKKKK.", "................",
  "....S...S...S...", "...SSS.SSS.SSS..", "....S...S...S...", "......S...S....."};
static const char *const IC_STORM[16] = {
  "................", "......KKKK......", ".....KGGGGK.....", "....KGGGGGGKKK..",
  "...KKGGGGGGGGGK.", "..KGGGGGGGGGGGGK", ".KGGGGGGGGGGGGGG", ".KGGGGGGGKKKGGGH",
  ".KGGGGGGKYYYKGGK", ".KHHHHHKYYYKHHHK", "..KKKKKYYYKKKKK.", ".....KYYYYYK....",
  "......KKYYYK....", "......KYYYK.....", "......KYYK......", ".......KK......."};
static const char *const IC_FOG[16] = {
  "........KK......", ".......KCCK.....", "......KCCCCKKK..", ".....KKCCCCCCCK.",
  "....KCCCCCCCCCCK", "...KCCCCCCCCCCCK", "...KCCCCCCCCCCCK", "...KDCCCCCCCCCCK",
  "....KDDDDDDDDDDK", "..KKKKKKKKKKKKK.", ".KCCCCCCCCCCK...", ".KDDDDDDDDDDK...",
  "..KKKKKKKKKKKKK.", "....KCCCCCCCCCCK", "....KDDDDDDDDDDK", ".....KKKKKKKKKK."};