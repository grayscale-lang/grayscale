## Related issue

Closes #

## Summary

<!-- 1-3 bullet points describing what this PR does and why -->

-

## Type of change

- [ ] Bug fix
- [ ] New feature
- [ ] Refactor
- [ ] Tests
- [ ] Documentation
- [ ] CI/Build

## Checklist

- [ ] `make selfhost build` compiles with zero warnings
- [ ] Tests added/updated (unit, integration, or both as appropriate)
- [ ] No `@` before module names in any text (it tags GitHub users)
- [ ] Added yourself to the `Contributors:` section of the header of each source file you changed

### If adding user-facing stdlib/builtin/type

- [ ] C implementation in `grayc/src/stdlib/<module>.h` and `.c` (with `@man` block)
- [ ] Typechecker wired in `grayc/src/typechecker/typechecker.c`: signature, argument types, fallibility
- [ ] Codegen wired in `grayc/src/codegen/codegen.c`: emits the C call
- [ ] `./gray selfhost/tools/gen_stdlib_sigs.gray` run and `selfhost/typechecker/stdlib_sigs.gray` committed
- [ ] `STANDARD.md` updated
- [ ] `./grayc/grayc scripts/generate_man_data.gray -o generate_man_data.bin && ./generate_man_data.bin && rm generate_man_data.bin` run and `cli/man_data.gray` committed
