#!/bin/sh
# copies the kit and the proposals beside the page
cd "$(dirname "$0")" && cp core/*.js page/core/ && cp proposals/*.js page/proposals/
