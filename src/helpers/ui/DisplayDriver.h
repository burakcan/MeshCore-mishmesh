#pragma once

#include <stdint.h>
#include <string.h>

using ColorVal = uint16_t;

class UIColor {
public:
  // color definitions (by element _type_)
  static ColorVal window_bkg, title_bkg, title_txt, primary_txt, secondary_txt, warning_txt, popup_bkg, popup_txt, corp_blue;
};

class DisplayDriver {
  int _w, _h;
protected:
  DisplayDriver(int w, int h) { _w = w; _h = h; }
  void setLogicalSize(int w, int h) { _w = w; _h = h; }
public:
  //enum Color { DARK=0, LIGHT, RED, GREEN, BLUE, YELLOW, ORANGE }; // on b/w screen, colors will be !=0 synonym of light
  // [mishmesh] mishmesh draws in these semantic colors and resolves them to the
  // UIColor palette in Canvas (mishmesh::themedColor), which is also where the
  // light/dark swap happens. Never pass one of these to setColor() directly.
  enum Color { DARK=0, LIGHT, RED, GREEN, BLUE, YELLOW, ORANGE };
  // [/mishmesh]

  int width() const { return _w; }
  int height() const { return _h; }

  virtual bool isOn() = 0;
  virtual bool isEink() { return false; } // default to non-eink, override in eink drivers
  virtual void forceFullRefresh() {} // next refresh will be full for eink
  virtual void setBusyHook(void (*hook)()) {} // eink: hook is called repeatedly while waiting for panel refresh
  // [mishmesh] optional panel brightness (contrast); default unsupported
  virtual bool supportsBrightness() const { return false; }
  virtual void setBrightness(uint8_t value) { (void)value; }
  // lets the UI drain input while an eink panel blocks on a refresh
  virtual void setBusyPoll(void (*cb)(const void*), const void* ctx) {}
  // True when this driver's palette puts window_bkg at the light end (black on
  // white, as e-ink does) instead of the mono-OLED's white on black. mishmesh
  // draws in semantic DARK/LIGHT and needs the polarity to resolve them.
  virtual bool hasLightBackground() const { return false; }
  // Panels with pixels to spare can trade resolution for size: the UI draws into
  // a smaller logical canvas and the driver magnifies it by a whole number, which
  // for bitmap glyphs is exact. width()/height() change, so whoever holds a canvas
  // has to rebuild it afterwards.
  virtual bool supportsUiScale() const { return false; }
  virtual void setUiScale(int mult) { (void)mult; }
  // Panels that can be turned, in quarter turns clockwise from the variant's
  // default. Like setUiScale this changes width()/height(), so a held canvas has
  // to be rebuilt. Rotating the controls to match is the UI's business, not this
  // layer's.
  virtual bool supportsOrientation() const { return false; }
  virtual void setDisplayRotation(int quarters) { (void)quarters; }
  // A bistable panel keeps its last flush with the display off, and mishmesh
  // paints its sleep face there. Ask the driver to leave the glass alone in
  // turnOff() and to keep flushing frames while off. No-op elsewhere.
  virtual void setRetainImageWhenOff(bool retain) { (void)retain; }
  // [/mishmesh]
  virtual void turnOn() = 0;
  virtual void turnOn(int max_partial) { turnOn(); }
  virtual void turnOff() = 0;
  virtual void turnOff(bool blank) { turnOff(); }
  virtual void clear() = 0;
  virtual void startFrame(ColorVal bkg = UIColor::window_bkg) = 0;
  virtual void setTextSize(int sz) = 0;
  virtual void setColor(ColorVal c) = 0;
  virtual void setCursor(int x, int y) = 0;
  virtual void print(const char* str) = 0;
  virtual void printWordWrap(const char* str, int max_width) { print(str); }   // fallback to basic print() if no override
  virtual void fillRect(int x, int y, int w, int h) = 0;
  virtual void drawRect(int x, int y, int w, int h) = 0;
  virtual void drawXbm(int x, int y, const uint8_t* bits, int w, int h) = 0;
  // [mishmesh]
  // Blit a full-screen 1bpp buffer to the panel at device origin. Bytes are 8 vertical
  // px, LSB = top, in SSD1306 page order: all w columns of the top 8 rows, then the next
  // 8. Portable default: per-pixel via fillRect; mono drivers override with a fast buffer
  // copy. h must be a multiple of 8.
  virtual void blitColumnMajor1bpp(const uint8_t* buf, int w, int h) {
    int pages = h / 8;
    for (int p = 0; p < pages; p++) {
      for (int x = 0; x < w; x++) {
        uint8_t bits = buf[p * w + x];
        for (int bit = 0; bit < 8; bit++) {
          if (bits & (1 << bit)) {   // only lit pixels are drawn (background already cleared)
            setColor(UIColor::primary_txt);
            fillRect(x, p * 8 + bit, 1, 1);
          }
        }
      }
    }
  }
  // [/mishmesh]
  virtual uint16_t getTextWidth(const char* str) = 0;
  virtual void drawTextCentered(int mid_x, int y, const char* str) {   // helper method (override to optimise)
    int w = getTextWidth(str);
    setCursor(mid_x - w/2, y);
    print(str);
  }
  virtual void drawTextRightAlign(int x_anch, int y, const char* str) {
    int w = getTextWidth(str);
    setCursor(x_anch - w, y);
    print(str);
  }
  virtual void drawTextLeftAlign(int x_anch, int y, const char* str) {
    setCursor(x_anch, y);
    print(str);
  }
  
  // convert UTF-8 characters to displayable block characters for compatibility
  virtual void translateUTF8ToBlocks(char* dest, const char* src, size_t dest_size) {
    size_t j = 0;
    for (size_t i = 0; src[i] != 0 && j < dest_size - 1; i++) {
      unsigned char c = (unsigned char)src[i];
      if (c >= 32 && c <= 126) {
        dest[j++] = c;  // ASCII printable
      } else if (c >= 0x80) {
        dest[j++] = '\xDB';  // CP437 full block █
        while (src[i+1] && (src[i+1] & 0xC0) == 0x80) 
          i++;  // skip UTF-8 continuation bytes
      }
    }
    dest[j] = 0;
  }
  
  // draw text with ellipsis if it exceeds max_width
  virtual void drawTextEllipsized(int x, int y, int max_width, const char* str) {
    char temp_str[256];  // reasonable buffer size
    size_t len = strlen(str);
    if (len >= sizeof(temp_str)) len = sizeof(temp_str) - 1;
    memcpy(temp_str, str, len);
    temp_str[len] = 0;
    
    if (getTextWidth(temp_str) <= max_width) {
      setCursor(x, y);
      print(temp_str);
      return;
    }
    
    // for variable-width fonts (GxEPD), add space after ellipsis
    // for fixed-width fonts (OLED), keep tight spacing to save precious characters
    const char* ellipsis;
    // use a simple heuristic: if 'i' and 'l' have different widths, it's variable-width
    int i_width = getTextWidth("i");
    int l_width = getTextWidth("l");
    if (i_width != l_width) {
      ellipsis = "... ";  // variable-width fonts: add space
    } else {
      ellipsis = "...";   // fixed-width fonts: no space
    }
    
    int ellipsis_width = getTextWidth(ellipsis);
    int str_len = strlen(temp_str);
    
    while (str_len > 0 && getTextWidth(temp_str) > max_width - ellipsis_width) {
      temp_str[--str_len] = 0;
    }
    strcat(temp_str, ellipsis);
    
    setCursor(x, y);
    print(temp_str);
  }
  
  virtual void endFrame() = 0;

  // [mishmesh] Make the next flush a full (non-partial) panel refresh. Partial
  // refreshes leave residue on e-ink that nothing else clears; a full one costs
  // a couple of flashing seconds and resets the panel. No-op where the
  // distinction does not exist.
  virtual void refreshFull() {}
  // [/mishmesh]
};
