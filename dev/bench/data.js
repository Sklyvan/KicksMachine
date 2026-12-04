window.BENCHMARK_DATA = {
  "lastUpdate": 1796414005345,
  "repoUrl": "https://github.com/Sklyvan/KicksMachine",
  "entries": {
    "Benchmark": [
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "4a7aa2dc54f21f2717e3dc0faf6179da536610f053c97264e86134f649a8658f",
          "message": "Merge pull request #1 from Sklyvan/chore/harness\n\nchore(harness): agents, skills, policy hooks and settings",
          "timestamp": "2026-12-03T08:08:52+01:00",
          "tree_id": "45229399440300058b88679d48c5a0e6df7d2b5afb48f51b35e7a4adb2252074",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/4a7aa2dc54f21f2717e3dc0faf6179da536610f053c97264e86134f649a8658f"
        },
        "date": 1796281779094,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 778.3031316856471,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 778.1740242199711 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 778.1529318180258,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 778.080505537662 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.29270111814477867,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3537671775727278 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.00037607598662856115,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004546119075708524 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3497.8150756123237,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3494.8396532051133 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3483.6591145770567,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3481.9679513689944 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 29.626953884827195,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25.208145153598448 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.008470131566243745,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007212961868073142 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.93413052384929,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.9332617581589937 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.92866067782409,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.927768581589958 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.014104843208568705,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.014544219114298082 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.004807162835436693,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004958377503761031 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "8c6fe98ea0775916c5b24c861c9b68a72c57473a000907e69a60c8d8fb091434",
          "message": "Merge pull request #3 from Sklyvan/feat/dsp-oversampling\n\nfeat(dsp): oversampling, second-order ADAA and nonlinear stage grouping",
          "timestamp": "2026-12-04T20:51:19+01:00",
          "tree_id": "d54c0685485b5945d1f4c044de9955632b3d2921b47ec6386740e5f24d4929fa",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/8c6fe98ea0775916c5b24c861c9b68a72c57473a000907e69a60c8d8fb091434"
        },
        "date": 1796414004706,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 670.059432645952,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 669.8002140272995 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 669.6585050030556,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 669.4098823614919 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.6769512202221584,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.648906965994116 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.0010102853377483125,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000968806746257128 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 2639.3150328463876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2638.823101208868 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 2630.392979272264,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2629.9446073431927 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 24.110100827357762,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23.96890457883244 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.009134984087654006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00908317975837489 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 823.2216123631049,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 823.0726084236063 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 825.4900836721039,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 825.3731209895698 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 4.0029577470519975,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.0834155251564 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0048625518170754495,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0049611850562943415 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 5584.746085199788,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5584.390498536521 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 5591.642076546161,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5591.240869177907 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 10.888006873607003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.91491013985643 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.001949597476322417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019545392004224737 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 930.8449411934138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 930.7727252152035 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 934.2086097058473,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 934.1235349791775 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 20.29880947877026,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.273135952755855 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.02180686447384636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.021780973382163206 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 5848.665933082542,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5848.294113650289 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 5833.1042540145245,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5832.839202558711 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 45.30327712021456,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45.30609284794449 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0077459163574311795,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007746890284159478 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1585.3621834189366,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1585.238516394832 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1584.9203476494138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1584.8020317173664 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 3.2382879123253296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.1971381848849756 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0020426171042769235,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0020168183852584814 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1184.017270180847,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1183.9041322174169 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1183.9113862349705,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1183.784720188878 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 0.4989864871717531,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4779807728782024 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.00042143514266100004,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004037326670893181 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 3342.2688582321944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3341.9691106646715 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 3342.07950429704,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3341.7159442835327 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 1.4458917897507226,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4158586619188078 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0004326078634246945,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004236600085262946 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 7923.0239763632635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7922.275393096888 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 7922.451668044057,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7921.641407337779 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 3.331369878594009,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.114052569478645 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0004204669692446314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003930755262802513 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 14052.54787389888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14051.157502056867 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 14050.368129552526,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14048.907691690281 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 9.135709427354026,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.263280366746196 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0006501105357785429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006592538988613711 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 26292.24526742794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26289.8602088342 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 26292.654785155995,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26289.586651142046 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 1.1322802810002903,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.956588860198963 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.00004306518022646823,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00003638622847745382 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 32275.199787910864,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32272.15428097201 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 32279.887731108138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32276.68094425769 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 10.49656758821192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.202321892493966 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0003252208400625783,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003161338968470835 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 9531.589596790687,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9530.651235466099 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 9529.456109335746,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9528.405983545239 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 8.694668693986454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.694980119917695 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0009121950337553321,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000912317522181627 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 20278.471675197354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20276.390318382917 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 20276.02845493198,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20273.548451461837 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 12.42106364273156,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.915643021345447 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0006125246439515357,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005876609610608318 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 46168.54511174125,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46163.87681455607 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 46168.274507219154,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46163.52277671576 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 27.513980075159417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.647858772857557 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.0005959464394766526,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005772448202282514 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 207.77184908216344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 207.75158783304852 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 207.76790667963027,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 207.73903558589512 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.13663054917843917,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.13376467198820619 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0006575989470277494,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000643868349616182 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 423.52765573316873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 423.488198006938 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 421.7256222969289,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 421.6913870018915 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 3.9041557946381396,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.8985836924692223 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.009218183846529823,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009205885100971225 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 179.44314121558043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 179.42682490087864 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 179.49838294165508,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 179.48291846813035 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.1083057163401708,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.10728750427706268 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0006035656509716015,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00059794573267588 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 386.3859147061728,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 386.34914341859786 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 386.4289652355371,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 386.3835798898247 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.17925942890648167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1779651435611806 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.00046393882924743645,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004606329445600987 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 220.36515808064559,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 220.34504705391532 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 220.3970287797424,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 220.38182033250308 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.18168521731928106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.17936192034070728 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.000824473428112401,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008140047745063221 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 386.4424914441395,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 386.4038044548391 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 386.45126621200734,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 386.3982317431336 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.06947163858325126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07168282061643157 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0001797722562123928,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018551271956953388 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 48.83089965925677,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48.826166811606875 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 48.83014892766212,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48.82490675254921 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.04083801691978005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03969853095124906 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.0008363150628955998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008130585205351814 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 62.02282790507659,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.017352485692854 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 61.99144431946466,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 61.985795281140575 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.07996635871417548,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08051437908460923 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.0012893052673535097,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001298255663254628 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.1864098937500387,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.1862007943750066 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.1860616750000617,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.1858711562499966 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.0017711869739773169,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0017439526970855408 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.0008100891690255989,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007977092962241394 ms\nthreads: 1"
          }
        ]
      }
    ]
  }
}