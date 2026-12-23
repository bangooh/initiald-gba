// Private packaging step. Never send input or output files to source control.
package main

import (
	"fmt"
	"os"

	"github.com/bangooh/initiald-gba/builder/internal/bundle"
)

func main() {
	if len(os.Args) != 4 {
		fmt.Fprintln(os.Stderr, "Usage: pack gds-0033.chd verified.gba", bundle.FileName)
		os.Exit(2)
	}
	if err := bundle.Pack(os.Args[1], os.Args[2], os.Args[3]); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}
