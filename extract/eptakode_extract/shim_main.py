import sys

from eptakode_extract.shim import main

# argv[0] is the shim path passed by the launcher script ("$0")
sys.exit(main(sys.argv[1:]))
