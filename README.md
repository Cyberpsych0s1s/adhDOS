# adhDOS

<img align="right" width="48%" src="assets/adhDOS-github-ascii.png" alt="ASCII skull beside the adhDOS Operating System wordmark">

*The OS of tomorrow for the people of yesterday.*

adhDOS is a 32-bit x86 kernel written in C. I'm building it to learn how operating systems and CPUs work. Eventually, I'd like to get it to a point where I'm happy to call it a proper operating system.

<br clear="both">

## Setup

On an x86-64 PC, open a terminal in Ubuntu or Debian. On Windows, use Ubuntu in WSL2 with GUI support.

```bash
sudo apt update
sudo apt install -y git build-essential gcc-multilib grub-pc-bin \
    grub2-common xorriso mtools qemu-system-x86 qemu-system-gui

git clone https://github.com/Cyberpsych0s1s/adhDOS
cd adhDOS
make run
```

`make run` builds adhDOS and opens QEMU. Click inside the QEMU window and type `help` at the `adhSH>` prompt. Type `shutdown` to quit.

### Artwork

The startup logo and README banner adapt [Humanskull ref front.JPG](https://commons.wikimedia.org/wiki/File:Humanskull_ref_front.JPG) by Meddlingwithnature. The skull was masked, mirrored, relit, halftoned, rotated, and combined with shadows and hexadecimal digits. The terminal version uses Braille dots. The banner adds pixel lettering. The source and adapted artwork are licensed under [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/).
