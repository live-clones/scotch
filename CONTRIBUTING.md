# How to contribute

First of all, thank you for wanting to contribute to Scotch. The Scotch project started more than thirty years ago, and is still backed by ongoing research. In spite of its evolving nature, and of the new features we introduce regularly, we aim at offering the best possible reliability.

## The Scotch Consortium

The Scotch Consortium was created to support the development of Scotch and to guarantee its sustainability for users for whom Scotch is a strategic building block within their industrial processes. Consortium members enjoy privileged access to the development team and to the scientific and industrial roadmap of Scotch, as well as formal support, early access to new releases, and tailored development services.

Joining the Consortium is one of the many ways to contribute to Scotch. Please feel free to contact us to discuss membership conditions and fees.

## Contributions

Consortium members carry special weight in defining the project roadmap. That said, any contribution is welcome, provided that it does not conflict with the long-term development of the project. Feel free to discuss it with the development team (see the "Contact" section below). Your contributions must not introduce any regression and must pass the existing tests.

## Testing

Scotch has been adapted to many environments (Linux, macOS, Windows) and architectures (32- and 64-bit integers). Over time, many unit and integration tests have been added. However, by nature, tests cannot cover all cases, and bugs may still appear in less tested situations.

Before submitting a contribution, please check that it does not make any of the existing tests fail. Also consider proposing new tests that validate your contribution and help prevent potential regressions. If you are adding a new functionality, please write a test for it. Tests must be placed in separate commits.

## Bug reporting

When reporting a bug, please try to provide as much relevant material as possible to ease diagnosis and fixing. AI-based analysis may be very useful in this respect, to provide structured arguments to the development team, especially when test case data cannot be shared with us.

## Crafting your contributions

To be accepted, your contributions must be based on the most recent master branch. AI-generated bug fixes are generally not relevant, as they will most often not be incorporated as-is: effectively fixing a bug may require a more substantial algorithmic change than merely fixing the symptom.

Only submit code of which you are the author, since a transfer of copyright holdership will be requested from you (see below).

Code intended to be integrated into Scotch must comply with the Scotch coding conventions (the "Scotch style"), defined in its maintenance manual. Otherwise relevant code may be rejected on the sole ground of stylistic non-compliance. This strict rule aims to guarantee the long-term readability of the code. Stylistic compliance includes writing useful comments in accordance with the Scotch style.

When you're done, submit a pull request and wait for one of the maintainers to review it. We will let you know if there is any problem or any changes that should be considered, or we will undertake the integration ourselves.

## Documentation

If you write some new code or change some part of the existing code in an important way, these new features should be adequately documented in the maintenance manual. Documentation updates must be placed in separate commits.

## Rights management

In order to guarantee the legal stability and sustainability of the project, all rights related to the software are centralized by [Inria](https://www.inria.fr/) and the other historical co-rightsholders of the software: the [CNRS](https://www.cnrs.fr), the [University of Bordeaux](https://www.u-bordeaux.fr/) and [Bordeaux INP](https://www.bordeaux-inp.fr).

Contributors outside these institutions who wish to see their contributions integrated into the Scotch project must therefore first agree to assign the rights on the code they have produced to Inria, which holds the technology transfer mandate on behalf of the other co-rightsholders. This transfer of rights will require signing a dedicated [Contribution and Assignment Agreement (CAA)](CAA.md). The assignment of rights to public institutions dedicated to producing and preserving knowledge is a guarantee of the preservation of the freedoms attached to the code. Inria will hold all the rights needed to choose the license best suited to the code and, in case of dispute, all the rights over the code required to defend it. This transfer will be carried out with respect for the work of the authors, who will retain authorship of their code and will be credited accordingly.

## Contact

In order to post issues, you must have an account on [Inria's GitLab](https://gitlab.inria.fr/scotch/scotch/). Please contact members of the development team to have your account created.

You may also exchange with us by e-mail, by contacting, e.g., the PI at [<francois.pellegrini@u-bordeaux.fr>](mailto:francois.pellegrini@u-bordeaux.fr).
