#include "gps_lc76g.h"

static HardwareSerial* s_port = nullptr;
static GPSData         s_last;
static String          s_line;

static double parse_deg_min_to_deg(const char* dm, bool isLon) {
  // dm format: ddmm.mmmm (lat) or dddmm.mmmm (lon)
  if (!dm || !*dm) return NAN;
  double val = atof(dm);
  int deg = 0;
  double minutes = 0.0;

  if (isLon) {
    deg     = int(val / 100);         // 3 digits for longitude degrees
    minutes = val - (deg * 100);
  } else {
    deg     = int(val / 100);         // 2 digits for latitude degrees (but still works)
    minutes = val - (deg * 100);
  }
  return double(deg) + (minutes / 60.0);
}

static int twoDigits(const char* p) {
  if (!p || !*p) return 0;
  return ( (p[0] ? (p[0]-'0') : 0) * 10 ) + (p[1] ? (p[1]-'0') : 0);
}

static void parse_time_hhmmss(const char* hhmmss, int& hh, int& mm, int& ss) {
  // e.g. 054452.000
  if (!hhmmss || !*hhmmss) { hh=mm=ss=0; return; }
  hh = twoDigits(hhmmss);
  mm = twoDigits(hhmmss+2);
  ss = twoDigits(hhmmss+4);
}

static void parse_RMC(char* sentence, GPSData& g) {
  // $GNRMC,hhmmss.sss,A,lat,NS,lon,EW,sog,cog,ddmmyy,...
  // fields (0-based after splitting by ','):
  // 0:$GNRMC 1:time 2:status 3:lat 4:N/S 5:lon 6:E/W 7:spd 8:cog 9:date ...
  char* tok = strtok(sentence, ",");
  int idx = 0;

  const char *f_time=nullptr, *f_status=nullptr, *f_lat=nullptr, *f_ns=nullptr;
  const char *f_lon=nullptr, *f_ew=nullptr, *f_date=nullptr;

  while (tok) {
    switch (idx) {
      case 1: f_time = tok;   break;
      case 2: f_status = tok; break;
      case 3: f_lat = tok;    break;
      case 4: f_ns = tok;     break;
      case 5: f_lon = tok;    break;
      case 6: f_ew = tok;     break;
      case 9: f_date = tok;   break;
    }
    tok = strtok(nullptr, ",");
    idx++;
  }

  // Validity
  bool valid = (f_status && *f_status == 'A');
  g.valid = valid;

  // Lat/lon
  if (f_lat && *f_lat && f_ns && *f_ns) {
    double lat = parse_deg_min_to_deg(f_lat, /*isLon=*/false);
    if (*f_ns == 'S') lat = -lat;
    if (!isnan(lat)) g.lat = lat;
  }

  if (f_lon && *f_lon && f_ew && *f_ew) {
    double lon = parse_deg_min_to_deg(f_lon, /*isLon=*/true);
    if (*f_ew == 'W') lon = -lon;
    if (!isnan(lon)) g.lon = lon;
  }

  // Time & Date (UTC)
  if (f_time && *f_time) {
    int hh=0, mm=0, ss=0;
    parse_time_hhmmss(f_time, hh, mm, ss);
    g.hour = hh; g.minute = mm; g.second = ss;
    g.hasTime = true;
  }
  if (f_date && *f_date) {
    // ddmmyy
    int dd = twoDigits(f_date);
    int mo = twoDigits(f_date+2);
    int yy = twoDigits(f_date+4);
    if (yy < 80) yy += 2000; else yy += 1900;  // map 00..79 -> 2000..2079
    g.day = dd; g.month = mo; g.year = yy;
    g.hasTime = true;
  }
}

static void parse_GGA(char* sentence, GPSData& g) {
  // $GNGGA,hhmmss.sss,lat,NS,lon,EW,fix,sats,hdop,alt,M,geoid,M,age,sta
  // fields:
  // 0:$GNGGA 1:time 2:lat 3:N/S 4:lon 5:E/W 6:fix 7:sats 8:hdop 9:alt 10:M ...
  char* tok = strtok(sentence, ",");
  int idx = 0;

  const char *f_time=nullptr, *f_lat=nullptr, *f_ns=nullptr;
  const char *f_lon=nullptr, *f_ew=nullptr, *f_fix=nullptr, *f_sats=nullptr;
  const char *f_hdop=nullptr, *f_alt=nullptr;

  while (tok) {
    switch (idx) {
      case 1: f_time = tok;  break;
      case 2: f_lat = tok;   break;
      case 3: f_ns = tok;    break;
      case 4: f_lon = tok;   break;
      case 5: f_ew = tok;    break;
      case 6: f_fix = tok;   break;
      case 7: f_sats = tok;  break;
      case 8: f_hdop = tok;  break;
      case 9: f_alt = tok;   break;
    }
    tok = strtok(nullptr, ",");
    idx++;
  }

  // Lat/lon (GGA also has them; we prefer RMC for validity/date but keep this as a backup)
  if (f_lat && *f_lat && f_ns && *f_ns) {
    double lat = parse_deg_min_to_deg(f_lat, /*isLon=*/false);
    if (*f_ns == 'S') lat = -lat;
    if (!isnan(lat)) s_last.lat = lat;
  }
  if (f_lon && *f_lon && f_ew && *f_ew) {
    double lon = parse_deg_min_to_deg(f_lon, /*isLon=*/true);
    if (*f_ew == 'W') lon = -lon;
    if (!isnan(lon)) s_last.lon = lon;
  }

  // Fix quality (0=invalid, 1=GPS, 2=DGPS, …)
  if (f_fix && *f_fix) {
    int fix = atoi(f_fix);
    s_last.valid = (fix > 0) || s_last.valid; // keep RMC's validity if already set
  }

  // Sats / HDOP / Alt
  if (f_sats && *f_sats) s_last.sats = atoi(f_sats);
  if (f_hdop && *f_hdop) s_last.hdop = atof(f_hdop);
  if (f_alt && *f_alt)   s_last.alt  = atof(f_alt);
}

namespace gps_lc76g {

void begin(HardwareSerial &serial, uint32_t baud, int rxPin, int txPin) {
  s_port = &serial;
  s_port->begin(baud, SERIAL_8N1, rxPin, txPin);
  s_line.reserve(128);
  s_last = GPSData{}; // reset fields
}

bool read(GPSData &out) {
  bool updated = false;

  while (s_port && s_port->available()) {
    char c = s_port->read();

    if (c == '\r') continue;
    if (c == '\n') {
      if (s_line.length() >= 6 && s_line[0] == '$') {
        // Copy to a modifiable buffer for strtok
        char buf[200];
        size_t n = min(s_line.length(), sizeof(buf)-1);
        s_line.substring(0, n).toCharArray(buf, n+1);

        // Decide sentence
        if (strncmp(buf, "$GNRMC", 6) == 0 || strncmp(buf, "$GPRMC", 6) == 0) {
          parse_RMC(buf, s_last);
          updated = true;
        } else if (strncmp(buf, "$GNGGA", 6) == 0 || strncmp(buf, "$GPGGA", 6) == 0) {
          parse_GGA(buf, s_last);
          updated = true;
        }
      }
      s_line = "";
    } else {
      if (s_line.length() < 190) s_line += c;
    }
  }

  if (updated) out = s_last;
  return updated;
}

} // namespace