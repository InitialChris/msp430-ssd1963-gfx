// SSD1963_pages.cpp
// Off-screen pages of the SSD1963 frame buffer.

#include "SSD1963_16bit.h"

// Frame buffer lines the controller can scan (datasheet 1.1).
#define SSD1963_BUFFER_LINES 864UL

// Lines of one page: the panel height, taken from SSD1963_Config.
#define SSD1963_PAGE_HEIGHT ((uint32_t)SSD1963_Config.height)

// Pages that fit in the frame buffer (1 to 255).
#define SSD1963_PAGE_COUNT \
  (SSD1963_PAGE_HEIGHT ? \
   ((SSD1963_BUFFER_LINES / SSD1963_PAGE_HEIGHT) < 1 ? 1 : \
    ((SSD1963_BUFFER_LINES / SSD1963_PAGE_HEIGHT) > 255 ? 255 : \
     (SSD1963_BUFFER_LINES / SSD1963_PAGE_HEIGHT))) : 1)


/**
 * @brief Number of full-screen pages that fit in the frame buffer.
 * @return Page count, 1 to 255 (3 on a 480x272 panel).
 * @note Folded at compile time from SSD1963_Config.height.
 */
uint8_t SSD1963_16bit::availablePages(void) const {
  return (uint8_t)SSD1963_PAGE_COUNT;
}

/**
 * @brief Returns the page that drawing currently writes to.
 * @return Page index selected with setPage().
 */
uint8_t SSD1963_16bit::getPage(void) const { return _page; }

/**
 * @brief Returns the page currently shown on the panel.
 * @return Current page index (0 to availablePages()-1).
 */
uint8_t SSD1963_16bit::getShownPage(void) const { return _shownPage; }

/**
 * @brief Selects the page that the next drawing calls write to.
 * @param page Page index, 0 to availablePages()-1.
 * @return @c false if the page does not exist, @c true otherwise.
 */
bool SSD1963_16bit::setPage(uint8_t page) {
  if (page >= availablePages()) return false;

  _page = page;
  // 3 pages x 272 lines fit easily in 16 bits; only an absurd panel with more
  // than 65535 / height pages could wrap here.
  _pageOffsetY = (uint16_t)((uint16_t)page * SSD1963_Config.height);

  // The cached window holds the old page offset, so the next window must be
  // programmed again even when the bounds have not changed.
  windowInvalidate();
  return true;
}

/**
 * @brief Show a page on the panel.
 * @param page Page index, 0 to availablePages()-1.
 * @return @c false if the page does not exist, @c true otherwise.
 */
bool SSD1963_16bit::showPage(uint8_t page) {
  if (page >= availablePages()) return false;

  _shownPage = page;

  _setScrollStart((uint16_t)((uint16_t)page * SSD1963_Config.height));

  // 0x2A/0x2B are not affected by the scroll, so the cached window stays valid.
  return true;
}

/// @brief Advances the write page, wrapping to page 0.
void SSD1963_16bit::nextPage(void) {
  const uint8_t n = availablePages();
  uint8_t page = (uint8_t)(_page + 1);
  if (page >= n) page = 0;
  setPage(page);
}

/// @brief Moves the write page back, wrapping to the last page.
void SSD1963_16bit::previousPage(void) {
  const uint8_t n = availablePages();
  uint8_t page = _page;
  page = (page == 0) ? (uint8_t)(n - 1) : (uint8_t)(page - 1);
  setPage(page);
}

/// @brief Advances the visible page, wrapping to page 0.
void SSD1963_16bit::showNextPage(void) {
  const uint8_t n = availablePages();
  uint8_t page = (uint8_t)(_shownPage + 1);
  if (page >= n) page = 0;
  showPage(page);
}

/// @brief Moves the visible page back, wrapping to the last page.
void SSD1963_16bit::showPreviousPage(void) {
  const uint8_t n = availablePages();
  uint8_t page = _shownPage;
  page = (page == 0) ? (uint8_t)(n - 1) : (uint8_t)(page - 1);
  showPage(page);
}


#undef SSD1963_PAGE_COUNT
#undef SSD1963_PAGE_HEIGHT
#undef SSD1963_BUFFER_LINES