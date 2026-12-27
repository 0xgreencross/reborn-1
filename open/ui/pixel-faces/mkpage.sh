#!/bin/sh
# renders the page's pictures, then copies the kit and the interfaces beside the page
cd "$(dirname "$0")" && node mkstills.mjs && mkdir -p page/core page/proposals && cp core/*.js page/core/ && cp proposals/*.js page/proposals/
