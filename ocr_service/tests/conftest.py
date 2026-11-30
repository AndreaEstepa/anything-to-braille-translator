import os

# en los tests no se anuncia el servidor por mDNS ni se imprime el QR
os.environ.setdefault("A2B_ANNOUNCE", "0")
