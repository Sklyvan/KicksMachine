window.BENCHMARK_DATA = {
  "lastUpdate": 1797599883125,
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
          "id": "70530a8ce5cd21b58554dc62d3fbfd2687d0697fd1f8ef3bc7ed9c46b42de9bc",
          "message": "Merge pull request #15 from Sklyvan/fix/nonlinear-stage-protocol\n\nfix(dsp): enforce the ADAA order cap at compile time and harden RenderQuality defaults",
          "timestamp": "2026-12-04T21:36:11+01:00",
          "tree_id": "672c00a095a535e421294bcb1aa3ce51d8c6154dc226367e2db13b57b3bd41be",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/70530a8ce5cd21b58554dc62d3fbfd2687d0697fd1f8ef3bc7ed9c46b42de9bc"
        },
        "date": 1796416689015,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 567.8014599664331,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 567.7320825837675 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 565.4977651954791,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 565.4800463315071 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 4.4568878270729915,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.43158171761371 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.007849377187822783,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007805762354393353 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 1795.1286109851135,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1794.8827248657715 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 1792.6821657998967,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1792.3796294342878 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 7.959679367573062,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.850442787506003 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.004434044067296675,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004373791489966616 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 654.6369888436926,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 654.4760058247862 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 649.4065186366771,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 649.1308242181021 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 14.366080664413738,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.419729225265545 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.021945109899440655,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.022032479566754262 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 4082.417289509195,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4080.8597381724526 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 4076.7500897644763,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4076.682660906543 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 34.2289134078753,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35.19186964229506 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.008384471988161318,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008623641070804157 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 731.5865866967258,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 731.4979772530737 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 726.0579566200005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 726.0151187664683 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 18.46233969915972,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.4483601260495 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.02523602815426297,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.025219974216917056 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 3691.599835496546,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3691.381316795249 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 3686.8069935898957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3686.331507345077 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 20.431406866262368,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.456634061436166 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0055345670648818315,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0055417287746355156 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1011.0643699910281,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1011.0213347470766 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 994.4123286164664,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 994.376661665922 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 37.25944613057294,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37.24204276815525 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.03685170522911768,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.036836060217732156 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1102.469954575579,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1102.428299164139 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1110.8046431028947,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1110.7673288142475 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 13.550012506238705,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.536653841331935 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.012290595721000932,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012278942632001941 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 2713.8822747234813,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2713.785445638368 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 2701.9994141768752,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2701.953578435411 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 27.132964890336503,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.12349608102524 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.00999784152136853,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009994709097072682 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 6611.383873650678,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6610.900181471031 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 6579.1390805467145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6578.779824577978 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 91.87253317725254,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 91.94845461787936 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.013896112362104049,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.013908613364877543 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 9087.664732851334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9087.211575182011 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 9063.89627679669,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9063.280587953774 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 130.24452956267152,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 130.1475299655571 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.014332013051917043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.014322053458180911 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 17299.553037185153,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17298.20608934363 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 17291.37247317241,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17289.324232592855 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 92.01243057589463,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 92.2612177690187 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0053187750214190605,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00533357142888101 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 22268.666647698836,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22267.401593323237 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 22197.003572332145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22195.96844967137 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 192.24682209678582,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 192.18854129167786 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.008633063898176944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008630937044280218 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 7409.2617657111205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7408.884579399315 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 7428.788044175014,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7428.666542060074 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 88.55877172567688,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 88.58805550404294 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.011952442028099579,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011957003048794334 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 16045.446678151657,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16044.652650410839 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 16063.298414170655,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16062.878787878779 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 146.32837373355733,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 146.40380264557405 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.009119619831637716,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009124772336023443 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 31710.6669027345,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31708.60681308838 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 31283.66167637793,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31280.991214701942 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 1211.9789606885076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1212.399628511826 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.03821991396163274,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03823566376342284 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 146.2919331676555,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 146.28332582942744 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 145.35497174140838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 145.34867070591324 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 3.6574750327808467,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.657058480254217 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.02500120788334417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.02499983138555725 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 304.1956790674138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 304.176380154768 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 302.9132054718549,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 302.88813304637677 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 3.4836104308576106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.476732896028571 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.01145187348333635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011429989712743551 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 122.65763230139164,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 122.65063540764518 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 122.8323690499401,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 122.82236465130627 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 2.8642926930828314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.8652035408551035 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.02335193203505473,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.023360690560894615 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 187.13202302154136,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 187.12095471434534 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 187.00009125930677,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 186.98813418641777 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 2.646443165191205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.647336253133824 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.014142118075037131,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01414772737331951 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 167.66379444574292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 167.65565653320922 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 167.3955433119698,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 167.38692773806287 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 1.6669288241348763,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6653607894066034 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.009942091729734202,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009933221603392361 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 184.0951011942973,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 184.08843530393258 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 183.51858697543167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 183.51125457383506 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 1.5923887427311665,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5932397100107714 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.008649815950564218,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008654751763087729 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 27.97259940377392,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.971524751841038 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 27.872198431981207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.871242327469865 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.4186262118389328,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4183403953739206 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.014965581346095916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01495593819376565 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 36.59074783641078,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36.58915923503774 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 36.59261552958608,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36.5917765314548 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.9847822529883438,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9847533620956403 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.02691342241462486,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.026913801319398495 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 1.6671088023980758,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.6670276690647516 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 1.6677727386090773,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.6677022877697982 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.013817796449056102,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.013801964612753927 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.008288479089774883,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.008279385440853066 ms\nthreads: 1"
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
          "id": "1f8a014b2eaa2747950c1de06541d0220a9e77197af41ef7a051f6c3741a7f74",
          "message": "Merge pull request #16 from Sklyvan/build/fp-contract-off\n\nbuild: turn off floating-point contraction for GCC and clang (D-152)",
          "timestamp": "2026-12-04T22:18:12+01:00",
          "tree_id": "d4cce45c986ad1661a4bbc956a7f21da682ca0415fddb5286808aa07699c68b8",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/1f8a014b2eaa2747950c1de06541d0220a9e77197af41ef7a051f6c3741a7f74"
        },
        "date": 1796419208794,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 621.0719615475892,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 620.8974830247623 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 621.1526912437163,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 620.8968698972451 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.14711732104656025,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.11518219672776213 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.00023687644935696794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018550920220620137 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 1915.151999780795,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1914.7446335950026 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 1914.134689627756,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1914.031948269012 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 2.435755331049873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.495696160727065 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0012718339491218792,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013034094034990477 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 698.9295730031171,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 698.7195975922391 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 698.6917488485811,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 698.0943157034064 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 3.207598064031372,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.190400992657693 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.004589300822183221,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004566067709638734 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 4360.546365971035,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4359.788635400303 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 4361.114873962165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4360.314814122221 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 5.585240007227531,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.131924611473501 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0012808578417635456,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011771039930247222 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 854.109103657261,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 853.916065927259 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 847.2540862365811,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 847.0806898158047 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 17.64537109494306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17.58065626810695 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.020659387681721555,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.020588272044063598 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 4175.050050446983,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4174.742028203384 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 4111.1747166756595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4110.813745043286 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 151.02921262708873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 151.09593701472664 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.03617422804570198,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03619287994179401 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1221.3205917788912,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1221.2559959816217 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1206.2558402866764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1206.1695176218375 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 22.347634647993964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22.347024980745452 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.018297926685608354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01829839530309397 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1221.0815346965906,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1220.9369006444513 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1214.3196083763044,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1214.2681943431771 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 11.941788037898814,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.888246923408737 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.009779681125770247,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009736987158905365 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 3245.2340532237804,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3245.129604337853 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 3240.7824413354238,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3240.639758679413 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 12.281844956261908,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.286613966855835 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.003784579095015121,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0037861704969909316 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 7760.073275421557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7759.816082735348 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 7760.384694852422,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7760.104041234363 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 4.224447182720871,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.226568141955429 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0005443823831020953,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005446737521729453 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 8751.314856572695,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8751.05871289599 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 8750.118745323034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8749.832688949868 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 26.842464449064316,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.855463786669862 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.003067249309274277,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003068824546576785 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 16874.120898357723,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16873.532305768604 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 16878.64253252229,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16877.760213528243 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 11.518617337565134,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.627387763924505 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0006826202921591123,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006890903192776901 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 21899.40533774505,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21898.642371082587 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 21899.253714571198,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21898.089118491793 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 12.199955691879207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.385218517936877 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0005570907293474215,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005655701530744985 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 8084.788684003518,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8084.549324418127 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 8085.375965943162,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8085.028932025346 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 4.337218220333753,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.357854313448831 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0005364664915627701,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005390349095015857 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 17780.310696442884,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17779.71473820942 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 17515.635491606725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17514.913094524345 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 585.9642530804564,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 586.1884524724339 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0329557938038554,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.032969508290967585 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 35427.71408243106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35426.298775219824 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 35567.36250444696,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35565.280124002915 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 374.02669148902646,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 373.75217803165555 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.010557460484714417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010550133402394545 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 193.27305147347175,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 193.26746506327032 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 192.936236393626,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 192.93366842880693 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.6903553296044955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6880697926485212 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0035719171624878712,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0035601946371225314 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 322.3950721490882,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 322.38708169763476 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 322.1855030328094,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 322.17970906078506 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 0.5197772935025677,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.5205179532286731 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0016122370917077856,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016145744751548835 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 202.93356293356962,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 202.92645788157955 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 202.8314100680569,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 202.8207292975398 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.31591235322855316,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3162800739975186 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.001556727968808034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001558594563268276 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 196.848918036075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 196.84008348485258 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 197.01160684974636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 197.00801259761832 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.4855984265791474,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4840190076054219 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.002466858499522743,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0024589453481036984 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 244.10716093218144,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 244.0948983637365 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 243.40674957644418,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 243.39931014180866 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 1.19521147999167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1951465511880561 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.004896257346271488,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0048962373208108435 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 196.36459105038787,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 196.35857833887405 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 196.2438192818841,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 196.2370889315705 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.27436653335947736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.274244715983275 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0013972301823452168,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013966525847930397 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 42.63071032379828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 42.62874255909769 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 42.40616543809347,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 42.40401615552621 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.42587136882482285,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.42602535071059433 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.009989778861063999,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009993852155502378 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 51.07560364601174,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51.07328706387718 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 50.89838189267794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 50.89589177481293 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.3643494473801145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3634289654716721 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.007133531889418302,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0071158326860210255 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 1.8150906279683299,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8149929667546203 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 1.8140140659630504,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8139401767810281 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.012287697700726831,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.012285233674068469 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.006769743345807871,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.006768750016720798 ms\nthreads: 1"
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
          "id": "fb678bfab296f821ed9cf5524bafb624fa2ecf343793684fd7149ceb4992e866",
          "message": "feat(dsp): acceptance tests for P1-DSP-002, 007, 010 and P1-ENG-001 (#18)\n\n* feat(dsp): acceptance tests for P1-DSP-002, 007, 010 and P1-ENG-001 and the fixes they found\n\nTests first, then the code they required:\n- Denormal guard: 1e-38 feedback tail at most 10x a normal signal (median timing), MXCSR/FPCR\n  restore from clean, FTZ-only, DAZ-only, rounding-mode and flushed states and nested guards.\n  Every block process() now holds ScopedNoDenormals, and the guard writes the control register\n  only when it must (D-154). MSVC ARM64 uses _ReadStatusReg/_WriteStatusReg on ARM64_FPCR.\n- Envelope: per-stage durations within 1 sample at 44.1 to 192 kHz, full tension sweep monotone\n  and bounded at every rate. The sweep found an overshoot at tension +-1e-7 on long segments; the\n  curved recursion now runs on e^{kx} - 1. NaN tension is linear (D-156).\n- DC blocker: 0.5 DC below 1e-3 after 1 s, -3 dB point within 10% of design at 44.1, 48 and\n  96 kHz. KickRenderer runs the blocker before its final clipper (D-155), so the output respects\n  the clipper ceiling.\n- Sub-blocks: kSubBlock == 32 asserted, host sizes 1 to 4096 and irregular patterns with\n  zero-length calls bit-identical at three rates, subBlocksRendered() equals ceil(n / 32).\n- Oscillator: NaN frequency holds the phase (D-157).\n- Benchmarks: BM_DenormalTail, BM_DcBlockerTail, BM_EnvelopeCurved.\n- KM_DSP_VERSION 2 (D-158).\n\n* docs: contracts for P1-DSP-002, 007, 010 and P1-ENG-001, decisions D-154 to D-158, progress\n\n* test(dsp): run the denormal guard block test on arm64 too, no platform skip\n\n* chore(features): evaluator flips P1-DSP-007, P1-DSP-010 and P1-ENG-001; P1-DSP-002 fails on restore coverage\n\n* test(dsp): raise the inexact flag inside the denormal guard so the restore test covers sticky flags\n\nThe restore sections never changed the register inside the guard's scope, so a\ndestructor restoring only the flush bits, or only when they differ, passed.\nStart states now clear the sticky flags; the no-flush-bits, already-flushed and\nnested sections divide volatile operands inside the scope and assert the MXCSR\ninexact flag (bit 5) is set there. arm64 keeps the FPCR check: the guard does\nnot manage FPSR, where the flags live.\n\n* fix(dsp): use a private KM_ARM64_FPCR constant instead of defining ARM64_SYSREG\n\nDefining ARM64_SYSREG / ARM64_FPCR could collide with winnt.h on MSVC ARM64\n(C4005). The value 0x5A20 equals ARM64_SYSREG(3, 3, 4, 4, 0). D-154 updated.\n\n* test(dsp): preset a sticky flag before the denormal guard so the restore test catches dropped flags\n\nThe start states cleared every sticky flag, so a destructor writing the saved\nword with bits 0 to 5 masked off still passed. On x86 the no-flush-bits,\nalready-flushed and nested sections now start with MXCSR ZE (bit 2) set,\nassert it is still set inside the scope, and keep the whole-word check on\nexit. Mutations restoring only the flush bits, restoring only when the flush\nbits differ, and dropping pre-existing flags each fail; the original passes.\n\n* chore(features): evaluator flips P1-DSP-002 (FTZ/DAZ guard, restore test kills every restore mutant)",
          "timestamp": "2026-12-05T01:30:19+01:00",
          "tree_id": "b4078d05ef5ec8c9d4c0c85d80b916698909c47f5c13e1e5c59273b7d04cd73d",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/fb678bfab296f821ed9cf5524bafb624fa2ecf343793684fd7149ceb4992e866"
        },
        "date": 1796430777347,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 681.0279449641324,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 680.9577918603892 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 680.9598895696641,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 680.8661631099033 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.25675226629264725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.23409695207104084 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.0003770069469119503,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00034377600912897065 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 2243.515910164799,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2243.261949257964 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 2244.2343403952273,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2243.757723326359 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 2.4260543324626402,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.260885748008456 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0010813626600421266,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010078563267015346 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 958.7617185714043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 958.7133776933945 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 958.5452194755568,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 958.5343411764203 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 2.3662871748755196,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.3410325781710966 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0024680659740997884,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002441848244366296 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 5013.784450064076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5013.68147346854 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 5012.540386420265,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5012.479450386494 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 4.776974253715862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.758762885738473 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0009527681736806243,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009491554082406215 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1036.124490875775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1036.1037373852007 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1034.8619553730484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1034.843463739684 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 3.6175224378707838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.6064594662508433 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.003491397481409888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0034807899403513495 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 4946.005435352669,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4945.902248442466 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 4946.2246933448905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4946.147172739883 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 3.124657073389724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.10002287673817 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0006317536675264337,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000626786119299954 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1273.5356995796078,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1273.5040544578874 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1273.6678186228658,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1273.6261391990827 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 1.4221993913696185,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4218279175022421 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0011167330384527772,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011164690936987193 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1059.617196733327,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1059.5774694169013 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1059.1694241632595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1059.106878209218 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.0472893930250333,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0331098632256297 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.000988365794981151,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009750206030656381 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 2770.056847150725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2769.988778637733 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 2769.2067215856696,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2769.169380321692 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 1.553553454094905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5235881780547929 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0005608381126520515,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005500340614390814 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 6608.628329885856,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6608.337142531842 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 6607.2982522723905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6607.21917756232 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 3.3236616329126045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.255668920207706 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.000502927607213464,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004926608388748713 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 8136.235029506415,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8135.939125595638 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 8132.015837130571,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8131.501733273079 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 13.081259299090187,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.052855361850117 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0016077779527816519,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016043452587773033 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 14194.817299380931,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14194.523664400942 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 14192.040519427424,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14191.85744141229 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 17.20820056964568,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17.23452129889818 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0012122875699425995,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012141669355289029 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 20065.84089541132,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20065.340835220297 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 20067.03866548177,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20066.64587692386 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 6.106329771758889,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.046102484342074 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0003043146710664536,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003013206969168184 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 8326.09868825143,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8325.925670753477 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 8325.11431972379,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8324.926556362312 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 2.9345956461955223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9860221997468495 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.00035245746610431045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00035864146736690986 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 17662.187569367114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17661.834996468628 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 17653.175865200355,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17652.96281908991 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 19.66274650359329,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.628667524177427 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0011132679021989267,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011113605991734186 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 32440.197482700016,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32439.223287353136 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 32457.175003484976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32455.315498583503 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 29.00062314924469,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28.922926437458962 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.000893971843565699,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008916035436870325 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 245.0913793206038,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 245.08048780060804 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 245.17865061811762,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 245.16956921636475 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.2723095787755828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2657761676901568 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0011110532713571083,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001084444420995221 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 394.1873251774354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 394.1668202391625 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 394.277660912138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 394.2465927215729 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 0.1878970463703325,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.17819630758710114 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0004766694268664129,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00045208347947445134 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 287.1624867639596,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 287.1488781292488 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 286.8450488918684,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 286.82718029256137 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.6664825335662558,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6640335484902236 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.002320924787484822,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0023125061564452116 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 222.84630352981222,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 222.83822714099352 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 222.84019111215844,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 222.8372477660646 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.10569445474923214,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.10862470332939311 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.00047429305792856655,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004874599153073697 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 292.9036437050387,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 292.89332271327316 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 292.6420442250699,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 292.6384170528194 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.6709226659855939,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6660291222485163 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.002290591736923662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002273964855458733 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 264.190936967966,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 264.1833429007407 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 264.19392924498686,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 264.1882129557371 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.16731614317774396,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1668375793292743 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.000633315226850615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006315219479676232 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 58.74957691677216,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58.74717652407261 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 58.74148457811803,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58.73889921337953 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.1122409254085532,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.11306889467341023 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.00191049759503051,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019246694286163427 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 64.9123808931998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.90975437948768 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 65.17262241043682,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 65.17015779772294 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.4888971820895656,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4902338788648758 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.007531647666628454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0075525455850407 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3220.175450401374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3220.0412992233173 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3119.415452005773,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3119.290538342629 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 225.8226229100316,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 225.84131443059377 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.07012742826850764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07013615461549122 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3139.827472155317,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3139.6832460126416 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3118.8100953397898,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3118.6807270783384 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 46.66384288369053,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46.676920301474595 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.014861913050164632,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.014866760957734737 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 132347.56618174183,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 132342.03842811257 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 132244.72114111477,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 132239.77366332943 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 202.48567897284113,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 201.95460279884824 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.0015299539297517909,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001526004927818524 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 199.07618520176635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 199.0690877227028 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 199.1272276738834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 199.11632896589953 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.0829106080621397,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08090031643415099 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.00041647677736093207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004063931641001073 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 208.28695810970868,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 208.27804873841305 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 208.33412298667682,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 208.32302739100618 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.07987106985089401,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07477129943278396 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.0003834664953377658,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00035899750302871824 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 223.1039237014425,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 223.09431068068722 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 223.077444913644,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 223.0649935736022 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.08117238368148665,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08098928924207086 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.00036383216545358244,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00036302713858978714 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.1560572018460546,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.1560249723077054 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.155689584615175,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.155657640000011 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.0009620629758718451,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009513735394491142 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.0004462140313569183,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00044126276442466706 ms\nthreads: 1"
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
          "id": "3f578dac898956b05d0cc68f44096543aa0548dd2129c8f00debe6557eb6edea",
          "message": "feat(dsp): band-limited saw, square and triangle oscillators (P1-DSP-004) (#21)\n\nStateless 32-tap Kaiser windowed-sinc BLEP for saw and square and BLAMP for triangle, from tables generated by tools/dsp_design/design_blep.py. Aliasing at 5 kHz / 48 kHz: saw -121.4, square -118.9, triangle -131.1 dBFS. KM_DSP_VERSION 3. Decisions D-195 to D-197.",
          "timestamp": "2026-12-05T04:53:02+01:00",
          "tree_id": "e4cbfc782d6a0cfd5893eb667d6decd636da4d32880002f21c3e8f395db18e79",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/3f578dac898956b05d0cc68f44096543aa0548dd2129c8f00debe6557eb6edea"
        },
        "date": 1796442994208,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 789.2556799798563,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 789.0695355579813 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 787.9562156626276,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.7623704496475 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 3.1870637787517113,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.162606876594137 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.004038062518388278,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004008020502727604 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1544.8609708497816,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1544.5811552352955 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1545.1366996052764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1545.0561037963282 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 1.396945649969601,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.3571238744966974 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.0009042533123231036,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008786355251692544 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1537.107817294834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1536.034379398676 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1533.6419160525065,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1533.3283193887094 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 10.292707884257043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.258820885215872 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.006696152194692006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006027743264991568 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 875.5225364668877,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 875.4439959153593 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 876.1833848900736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 876.1157713748496 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 1.4421757412509004,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4405965290230505 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.00164721715453574,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016455610361651644 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3712.744804059511,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3712.5391753016934 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3713.741157093488,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3713.6431602063867 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 3.1999311349623363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.165597363288025 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.0008618774798266595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008526771607819541 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 787.9150076045205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.8671577121097 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 787.3030237824294,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.2471018329683 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 1.1531019379710226,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1509803563204064 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.001463485181576591,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014608812476239554 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2172.942224955829,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2172.670632980506 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2172.7333705717915,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2172.67062795959 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 0.4719520684555515,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3913559014583806 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.00021719494565261406,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018012665864660396 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 842.7141666015481,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.6395314143517 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 843.5820992588976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 843.4677922499457 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 3.010782229323728,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9933634402455995 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.003572720560122357,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0035523653100173283 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3721.118619637114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3720.5786819569307 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3712.92388078687,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3712.571699593009 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 20.16286736221353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.028568713030715 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.005418496270398343,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0053831864409049895 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1196.8804112627997,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1196.649958361775 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1196.7581996587096,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1196.5129027303715 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 1.1006863440945218,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.2054331827269498 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.0009196293411914179,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.001007339844290973 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 664.3611736492878,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 664.2776714691928 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 663.7336985781997,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 663.6812672985745 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 1.4290371737485286,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.3814319269353095 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.002150994414527464,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0020796001224608015 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 598.0881598980473,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 598.017709770604 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 596.9234137638146,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 596.8464231096016 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 2.4588672073561084,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.4719091544408034 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.004111211978808037,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.004133504934810396 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 642.3604001828141,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 642.31281151737 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 641.0671096892188,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 640.9809716636192 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 3.021216154527484,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.0418575228583653 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.0047033038675292765,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.004735788339130932 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3491.39940516156,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3491.1434903487943 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3490.783256989107,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3490.2548952318452 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 2.4826611655383823,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.485511432033438 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0007110791053776618,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007119476580967215 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1137.9282951938633,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1137.8426014283082 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1138.112429172452,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1138.046266708826 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 2.1343278926606413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.1236560968458074 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0018756259965370017,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0018663882809274585 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 7313.3480203236295,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7312.759822220379 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 7312.903587935211,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7312.250539911693 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 18.114691228256497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.21195334204224 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0024769354853503723,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0024904350456996863 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1264.7994937247865,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1264.7096430453037 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1264.7304833250387,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1264.714540888135 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 2.876380636971786,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.855763291089544 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.002274179149535358,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0022580386785168573 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7129.72467094231,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7129.15089595167 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7129.443310600055,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7128.819203756597 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 1.285945660269364,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.3220524568556329 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0001803639999606612,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018544318617331668 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1969.4389005211037,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1969.1766664183901 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1929.3388230036344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1929.0821188472269 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 60.53440658025867,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 60.400348143706296 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0307368797093637,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.030672894501418524 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1618.633805322413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1618.5155599296845 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1618.6552516004517,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1618.5693324923686 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.0928646757978044,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0873781249701282 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0006751772218053474,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006718366828783336 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 4377.75438741306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4377.457389063992 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 4377.733353344208,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4377.600805442914 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 4.267001601970959,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.341844120863636 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.000974701005209306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009918643940911161 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 10377.729657721482,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10376.868443853007 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 10377.555688622702,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10377.471161380989 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 19.438654305290935,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.341617859430162 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0018731124192301284,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0018639166492360846 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 15404.272728875334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15403.000110195175 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 15403.262992021846,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15402.089654868498 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 4.686954818478545,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.630392899260723 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.00030426329765590555,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00030061629982044134 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 29027.865782603367,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29025.47773403524 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 29029.42820438472,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29026.806887406536 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 7.730619806369471,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.152760710694311 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0002663171954929768,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002808829120884509 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 36652.468784010314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36649.975251151256 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 36646.55101506993,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36641.727971954766 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 39.87563723582663,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39.52983676447742 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0010879386453013615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010785774476951581 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 12646.538878973097,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12645.4487677358 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 12650.116844249862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12649.288387689965 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 10.586152434117944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.058786673051078 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0008370790249748984,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008745270236092367 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 26814.774466779178,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26813.359528924495 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 26809.65589995472,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26809.08266840551 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 30.771585206175683,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 30.673053485957478 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0011475608435304425,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011439466752709371 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 57007.25172750999,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57004.13771186449 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 57007.32219687209,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57002.61408083454 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 9.23220842564732,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.422101230995903 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.00016194796531810593,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014774543689383756 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 327.7018378173017,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 327.68323010427196 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 327.6017195382179,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 327.5859385454126 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.30704413093446725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.30857638906660795 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0009369618827272145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009416911233706283 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 525.9990076811962,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 525.960781047991 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 525.2734420868529,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 525.2180911095923 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 1.1305709145847163,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.13142918042118 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0021493784172116662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0021511664390009783 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 325.8284531086364,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 325.8083286286501 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 325.58642591571373,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 325.57139916577796 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 1.1023869698326458,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0986655752930132 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0033833354923889732,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0033721224374999035 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 487.05982827754497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 487.0252692017607 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 486.99105970981674,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 486.95722841282 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 1.2773278933306045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.281036035521572 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0026225277043434073,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002630327657579663 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 376.18485292774426,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 376.1621794534186 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 376.3926794399857,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 376.3765581920298 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.349415147068915,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3519431552473723 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.000928838958691484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009356154724506389 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 446.00674878503605,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 445.97890189605687 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 445.9616617507815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 445.9295524243188 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.17526962380526814,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.17199891761253008 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.000392975272869119,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00038566604133353686 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 62.5952754925017,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.53272714281968 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 62.41520413794537,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.40860923377418 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.3992461537983474,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.30328348541162814 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.0063782154588675494,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004849996142323254 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 79.51029351003764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 79.5036587411 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 79.54471887717577,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 79.53883842162415 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.08172496008215863,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08234640547817018 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.0010278538346967794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001035756175024944 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3773.2754289040413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3773.022745525006 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3773.010871498581,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.63955888778 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 0.978511030127766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9341677493747046 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.0002593266907133724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00024759133786900016 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3774.7011816306003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3774.433712841646 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3775.3158235043497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3775.011266710044 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 1.8126867086839664,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6480036488274095 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.00048021992244189223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004366227556786743 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 6025.575535110212,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6025.117976435418 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 6025.717577092771,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6025.211049048654 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 0.7620688272842251,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7228858058551528 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.00012647237145128353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00011997869729396181 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 239.04226346601126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 239.02172617076252 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 239.0438456742599,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 239.02406294963293 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.08363224844521415,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.09037493245680174 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.00034986385768182607,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00037810342141130653 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 255.53428210349003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.51264179168749 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 255.52578734222033,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.49929619779482 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.07738293755394646,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07299817991065664 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.00030282800772151103,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002856930263754624 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 256.6742248368879,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.65818136500224 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 256.6735415292192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.6555611758669 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.021507010723698854,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.023586522237455058 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.0000837910808432993,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00009189857931671334 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 3.2297968746544,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.229538071889395 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 3.2262823456221668,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.2261209631336287 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.00614619936076106,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.006206789935139546 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.001902967771438792,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0019218816428159813 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 2.5774508811808094,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.577238639852394 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 2.5755882140221003,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.575501402213957 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.005577160338740112,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.005556204033450264 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.002163827981926485,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0021558748761304008 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Sklyvan",
            "username": "Sklyvan",
            "email": "37016233+Sklyvan@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3f578dac898956b05d0cc68f44096543aa0548dd2129c8f00debe6557eb6edea",
          "message": "feat(dsp): band-limited saw, square and triangle oscillators (P1-DSP-004) (#21)\n\nStateless 32-tap Kaiser windowed-sinc BLEP for saw and square and BLAMP for triangle, from tables generated by tools/dsp_design/design_blep.py. Aliasing at 5 kHz / 48 kHz: saw -121.4, square -118.9, triangle -131.1 dBFS. KM_DSP_VERSION 3. Decisions D-195 to D-197.",
          "timestamp": "2026-12-05T03:53:02Z",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/3f578dac898956b05d0cc68f44096543aa0548dd2129c8f00debe6557eb6edea"
        },
        "date": 1796565648855,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 797.0304143959651,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 796.9742115964481 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 795.4058860549409,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 795.313909098454 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 4.517430756649407,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.532446716183963 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.00566782731882694,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0056870682265927446 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1563.441891589663,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1563.2461644069183 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1562.822010234765,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1562.6650125443148 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 7.301978172584363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.306767726111813 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.004670450633224315,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004674099250954462 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1551.207628134005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1550.96560562875 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1545.337445934921,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1545.2352222067188 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 14.111525303782603,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.186510883921898 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.009097122169749635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009146889416784192 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 884.7618555498245,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 884.6944286587059 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 883.4671541636887,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 883.3725727074398 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 7.186178022758275,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.178043382758743 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.008122160757362796,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008113584928574093 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3719.67945122306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3719.338660971549 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3717.993076378139,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3717.548617139696 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 3.557845210102946,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.526210158353738 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.000956492422736346,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009480745045767458 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 798.0462758226602,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 797.9817450820638 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 801.5613010558192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 801.4763674256506 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 5.617984862363134,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.61760978430253 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.007039673052257371,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007039772299208199 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2153.6237306459625,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2153.422060301824 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2140.1072194017297,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2139.868060516782 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 67.65493287562907,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 67.64049388733295 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.031414462941182636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03141069980394482 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 857.6657977162831,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 857.5630964955993 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 858.2122457622693,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 858.1142103865243 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 7.103068679793959,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.113220534061348 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.008281860718600865,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008294690575106678 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3840.16764129035,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3839.6335566698813 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3833.956353960077,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3833.429373350141 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 60.87753732605408,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 60.886679506984265 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.015852833264747363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0158574193626413 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1214.2264406250154,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1214.1330618055533 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1211.2425711805486,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1211.1601979166721 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 8.32758776302187,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 8.326045323016103 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.006858348232587736,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00685760530286057 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 671.1997081967122,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 671.1449623915146 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 669.2418707810778,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 669.1709257473492 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 7.138526842128966,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.135386796304603 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.010635473697251428,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.01063166260069781 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 611.0780006974674,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 611.0283100261554 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 610.7723478639866,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 610.7233312990427 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 7.170380377388315,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.158195148935126 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.011733985463728431,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.011714997540177338 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 659.2299571295323,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 659.1895097856501 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 659.9548518172928,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 659.9157604846275 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 3.8405775300504326,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.836763165103168 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.005825854071883139,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005820425094978795 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3538.1222676974853,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3537.8659942201543 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3534.480547810889,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3534.085795544316 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 21.775713669691505,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21.810410803751445 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0061545961451079404,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00616484932990207 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1145.840688910695,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1145.7630622912507 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1145.5531761541492,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1145.441929264449 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 4.731655199517428,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.7238790345659565 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0041294180293210084,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004122910914163469 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 7315.160277542306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7314.596221991982 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 7311.153883185296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7310.445114229838 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 12.796556093148322,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.788654339057041 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0017493199885768758,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001748374613024683 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1275.689811486804,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1275.5876771199858 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1270.7219029138262,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1270.6078518008237 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 14.93387836923545,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.901275453760277 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.011706512221674138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011681890411017682 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7222.430630290485,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7221.819948183863 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7225.066312134969,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7224.330396383402 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 38.69297461800939,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 38.59210459785088 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0053573341993390896,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005343819823084343 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1952.0091994554707,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1951.8474553342726 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1953.6078585639666,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1953.4385490749712 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 22.153449078841557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22.134560981260044 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.01134904952549478,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011340312953641803 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1620.7486832232537,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1620.5902021185952 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1620.2691737698042,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1620.078424062244 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.9770381779082549,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.9733737489600824 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0012198301922889318,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001217688312801283 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 4459.930151054376,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4459.637344905268 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 4460.0806047261185,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4459.841895623642 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 4.067108554140231,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.074585251774177 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0009119220293570565,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009136584292956069 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 10550.773024080729,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10550.100024050735 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 10552.934296365067,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10551.82221988385 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 8.782899427619292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.748844132447989 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0008324413204201718,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008292664631144274 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 15581.615925662429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15580.471314245073 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 15594.29946203168,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15592.5288991641 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 42.3289542843646,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 42.284412836440644 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0027165959221629988,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0027139366957262983 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 29460.621511358106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29458.33458928633 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 29442.481350361217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29439.848611286718 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 60.39686815104651,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 61.09317420004713 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0020500880515287637,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002073884184283318 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 38405.30313393494,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 38402.80744519798 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 38413.20435050919,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 38410.80775915184 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 91.69673780425975,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 91.80191120920429 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0023876061460698767,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0023905000002983775 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 12722.776915324499,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12721.7349027363 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 12671.516305691257,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12671.07290498001 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 105.2114277580501,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 105.10490931082629 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.008269533330520292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008261837722166291 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 26882.33701161734,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26880.422246079474 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 26900.369656070638,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26897.793067750037 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 26.30876266055468,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.13674328112844 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0009786635235316489,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009723338064356673 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 57048.76981039946,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57045.09411669006 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 57034.21254780536,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57028.98657335849 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 43.21774056237088,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 43.727060124707855 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.0007575578002120684,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007665349808216787 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 329.2279210132444,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 329.20918347009484 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 329.1289589271948,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 329.1172964974168 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.2872334735891944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2869497206364574 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.000872445668353989,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008716334022392901 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 525.6511712309511,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 525.6226819473652 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 525.7732368120755,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 525.7427794792698 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 0.3113105875778165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.31677844555095985 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0005922379795117748,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006026727088285763 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 328.4881501944189,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 328.4670124592426 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 328.21209206213035,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 328.1992323963582 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.6506067278767882,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6524679949672663 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0019806094298735594,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001986403414096954 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 485.6530764559672,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 485.6199730468679 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 485.68591837528146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 485.6568827538813 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.3223402098384306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3339856757507922 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0006637252505238815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006877511105140618 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 377.76977480918197,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 377.7432386501564 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 377.6644956663548,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 377.63466150320903 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.8823385403817297,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8885053212664996 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.002335651497866429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0023521408998385305 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 448.7873376254032,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 448.76176465701303 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 447.2864388213742,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 447.2727778182514 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 3.0426423092836936,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.0435102776724277 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.006779697318072165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006782017804031437 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 64.68130154003036,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.67625586315582 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 64.38768856440868,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.38133816872015 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.6745152336635366,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6752790903131203 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.01042828789161097,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010440911912741182 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 81.49358784832052,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 81.4879920499574 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 81.43984003187356,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 81.43582033179612 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.19978634036090098,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1992406291474854 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.0024515590199900416,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002445030539289004 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3818.7691496510292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3818.477627129654 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3794.5426691812545,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3794.251902067934 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 43.42731127123466,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 43.43151223009579 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.011372070310980482,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011374038680106975 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3823.7316275702115,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3823.4192377416484 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3812.1142897582367,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3811.886564937881 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 34.089751992882555,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 34.02442310474145 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.008915309784579436,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008898951694567092 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 6072.093942498979,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6071.589507219882 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 6076.960116070013,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6076.386414321102 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 35.68820771197199,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35.69843179289238 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.005877413631924881,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00587958585646188 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 244.3339431517696,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 244.3146410957425 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 245.00943904460797,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 244.9858725202756 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 1.6984743955278003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6982397496392878 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.0069514467520085076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006951035525430416 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 260.0418114991462,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 259.9523010625386 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 260.42578067043223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 260.40245237091233 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 3.1358536333780362,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.01515663430045 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.012059036257668633,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01159888418750743 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 258.32671776630076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 258.30826043165837 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 258.22819529940045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 258.1942644512695 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 1.5471961864393442,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5524111515195882 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.005989299906016841,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00600991679060266 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 3.2369625166666607,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.236685426851877 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 3.23341039814814,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.2330887824074828 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.011533507873572208,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.011533624882461709 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.003563065007453071,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0035634061891766074 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 2.5888244904411764,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5886040345588164 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 2.587759639705922,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5876091875000387 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.011381249388976207,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.011326930789464744 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.004396300108794422,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004375690773191284 ms\nthreads: 1"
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
          "id": "192d4db068c4de8dd4b8b99e353db37f1ddf137af0add4fec43b1903c6316374",
          "message": "feat(dsp): SIMD layer, comb filter, allpass disperser, phaser, resonator bank and ring modulator (P3) (#6)\n\nSIMD kernels with runtime dispatch and AVX2 symbol isolation (D-028), double-precision disperser cascade with an exact-zero float flush (D-175), comb filter with Thiran fractional delay, phaser with a dry tap from the chain input (D-164), resonator bank with an off-thread whole-bank solve published through a triple buffer and a float-checked resolved flag (D-176), ring modulator, and the D-051 state flush pinned per site (D-189). Evaluated: P3-DSP-007, 008 and 009 pass; 010 and 023 pass on merit and wait on their dependencies.",
          "timestamp": "2026-12-08T17:31:33+01:00",
          "tree_id": "a83eabd8a21033f7a2870e5117d6f56bcde358b34ad2eddf8dfe549246c0c4b6",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/192d4db068c4de8dd4b8b99e353db37f1ddf137af0add4fec43b1903c6316374"
        },
        "date": 1796747820191,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 804.5808593921581,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 802.2723232559895 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 793.7126396903669,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 793.4981712543947 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 28.274538286963622,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23.754450779908602 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.03514194745861139,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.02960896205854657 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1547.7149450786933,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1547.3418969847867 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1548.424359435193,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1548.2572337127078 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 6.0239207206332726,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.934855076393734 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.0038921383681069176,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003835516305710221 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1528.62035275999,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1528.181278655681 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1528.2849924761592,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1528.2361801838354 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 1.7236973554135857,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4903259955469301 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.0011276163844746512,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009752285388929436 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 874.3028778826838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 874.1360699452459 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 874.41545580403,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 874.2430335382967 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 0.4295679258238791,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.44142556143488376 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.0004913262173677983,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005049849521282582 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3714.5973556862205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3714.251555088101 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3714.7475578078506,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3714.5403951065878 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 3.8665372211294895,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.7933598468540586 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.001040903454908964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010212985821215013 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 787.9714703960736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.9129967197813 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 787.5820155950788,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.5054243742131 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 0.7413912807124348,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7634691260154199 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.0009408859439286231,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009689764341924485 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2188.3912060075318,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2188.240000745042 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2191.39422094877,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2191.277084646213 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 8.695062208888551,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.662546415507338 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.003973266838679951,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0039586820515839 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 842.6270171314711,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.5568583920992 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 842.5929256507688,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.5093480658139 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 0.6562019442189363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6617081901399801 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.0007787573040950243,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007853573127429723 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3781.1115911775405,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3780.7898743736223 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3779.7985393034296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3779.576095926971 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 5.049429330431807,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.082902824006111 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.001335435151454834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001344402358474951 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1195.7256902564127,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1195.6270153846156 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1196.3898068375963,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1196.3094717948704 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 2.0901193997674015,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.1151378177170037 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.0017479923838712489,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.001769061580660751 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 664.4368491493371,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 664.3777455576565 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 662.8692495274096,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 662.802430056712 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 3.9428524433795977,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.950634900946126 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.005934126694549736,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005946368504005347 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 598.5737333899731,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 597.6173111299925 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 596.5331852166494,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 596.3154333050128 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 4.934876426796169,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.5184953912701666 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.008244391879422944,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005887539275957872 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 641.0576557077646,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 640.9996637442914 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 640.5177369863062,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 640.4853305936075 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 1.351873488241667,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.3356024988482456 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.0021088173211957365,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0020836243361604103 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3550.187569090205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3549.9020347671576 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3549.341712980587,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3549.2227179291795 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 3.768470323656776,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.717932105019263 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0010614848512419612,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001047333720369308 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1221.1481466732916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1221.0731430807314 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1218.465048313379,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1218.4285133045735 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 5.578498611404473,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.554641101036081 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.004568240656632594,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004548983107614575 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 7494.348838399947,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7493.967592533333 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 7492.926805333355,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7492.681845333284 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 8.408752590444454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.503334586932747 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0011220124352044087,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011346906003977257 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1271.353384907708,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1271.2809145262277 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1269.8634972347454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1269.7931667260295 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 4.573909210609056,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.5680123401757005 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.0035976694323593523,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0035932359936970155 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7157.722651460269,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7157.268749043627 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7145.549113017607,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7145.16933764494 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 27.687662089178666,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.75206496686867 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0038682222597057484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003877465823897834 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1929.740227460495,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1929.6453279726823 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1930.1589029024442,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1930.074847166375 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 2.543064841270991,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.5388803275648084 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0013178275526844465,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013157238227981503 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1619.076220560499,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1618.9975556438922 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1619.6699010056616,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1619.6151329168044 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.0161167447147326,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0333047304801066 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0006275904320075609,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006382373629150728 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 4375.895129438888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4375.730253364384 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 4374.157488158792,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4374.0804450793385 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 6.456368767950421,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.520222992368451 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0014754395562441888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014900879658555786 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 10367.298291466304,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10366.807942292202 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 10370.675946115367,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10370.14099883513 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 9.11020359085828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.158891983853376 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0008787442335248727,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008834823636009461 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 15407.190588960317,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15406.429364380587 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 15406.828131877939,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15406.212056518887 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 3.671378704710598,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.467974963780167 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.00023828995192291862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00022509920253151376 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 29027.901550323226,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29026.607627259295 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 29028.125725418497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29026.71762560146 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 14.560468450381364,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.450338544592139 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0005016025159496668,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004978307741005747 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 37191.06677003649,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37189.05478265505 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 37228.95177244334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37226.49687215934 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 63.01958899925906,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.88565350026279 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0016944818869791519,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016909720848724726 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 12727.599883959127,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12726.913234094254 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 12722.381756205861,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12721.57962395517 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 19.78861493446121,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.7632229376668 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0015547797789747647,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0015528685215455782 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 26973.806581127465,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26972.443833082936 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 26986.08053018864,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26984.622009015944 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 18.58773986009957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.294800548471624 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0006891033271182682,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006782774546380634 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 57413.190681003834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57361.005262300445 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 57126.98664060091,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57123.600195503575 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 512.7336932516733,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 426.1142587767422 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.008930590464837556,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007428640011244689 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 327.55003132121806,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 327.5311852408611 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 327.1812837824184,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 327.1675407491246 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.7128881756559685,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.711268070578244 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0021764253014430685,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0021716041178038944 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 501.19619381009124,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 501.1676674943791 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 501.0420014854876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 501.0204173101118 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 1.11894601301906,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1105837283129902 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.00223255089890615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0022159923721045837 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 324.9943654591011,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 324.9791359757383 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 324.62582641930766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 324.6024207099731 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.6522635083719306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6544628321247725 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.002006999436591816,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002013861074988002 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 447.4537596627726,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 447.4351985406755 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 446.51491524466337,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 446.4908779302614 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 2.5418263134122077,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.5440697968660837 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.005680645784109349,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005685895533394892 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 376.71513816115964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 376.69630357461125 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 376.61162526376063,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 376.58414167931227 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.692436616308751,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6954258749446572 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.0018380907645195955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001846118128437956 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 486.7263201078766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 486.70368944833325 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 487.0209776863993,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 486.98997225078466 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.86029038924395,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8569537050910767 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0017675033251813416,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0017607298314553823 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 62.76573319047374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.762668706905515 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 62.774744314719044,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.772425190323304 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.02785550475470201,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.028516530094639853 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.0004438011529343495,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004543549642193959 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 82.44532791997923,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 82.44168952115191 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 82.42946667771989,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 82.4273737653414 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.11914259696794716,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.12004608624946497 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.001445110353416096,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014561332615419652 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3773.1341464729894,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.9150127198927 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3772.4790930062745,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.2962875128687 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 1.4392314563726005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4093011652103467 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.00038144189962552755,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00037353111863348923 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3772.8751646243823,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.724248008846 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3772.263603737511,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.1273669803827 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 1.4407993367760914,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4354570543348733 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.00038188364944736613,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003804828977608086 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 6035.812326727938,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6035.559206325959 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 6024.494144675018,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6024.283129264483 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 24.78478236877189,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24.79725317902363 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.004106287774889767,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004108526207983058 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 239.06613843555374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 239.05731308701243 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 238.95656685504005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 238.94378479081837 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.24673485186859662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.24619146814868803 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.001032077790201602,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001029842864748835 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 255.54778966257945,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.5376605342833 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 255.50994398136777,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.5031309250122 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.08941480490447976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08826585035039454 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.000349894651886997,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00034541229721617747 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 256.7463109417258,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.72939340510317 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 256.7045512601296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.69420645278956 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.16375935228414082,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1605281400276655 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.0006378255316833339,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000625281499319254 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 3.231522945622165,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.2312964672811524 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 3.224707880184313,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.2246048847926323 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.022201722954385154,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.02215058466187519 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.006870359062268908,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.006855014662431435 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 2.591809056617641,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5915264566176646 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 2.5837935257352407,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5836989080882944 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.0197816791661016,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.019495257641088583 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.007632382916323729,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.007522692886775641 ms\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_mean",
            "value": 514.9666973476781,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 514.9450578929188 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_median",
            "value": 514.9140181304866,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 514.9026904374489 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_stddev",
            "value": 0.3376832473107949,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.34045532028634395 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_cv",
            "value": 0.000655738029371653,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006611488256231417 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_mean",
            "value": 1109.465858017294,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1109.4061229626225 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_median",
            "value": 1109.8641937593104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1109.812140187702 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_stddev",
            "value": 1.0965471487633056,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.08289433646006 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_cv",
            "value": 0.000988355919958569,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009761027220295454 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_mean",
            "value": 311.7442641677985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 311.73133963037947 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_median",
            "value": 311.65669102887944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 311.6459486279087 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_stddev",
            "value": 0.21780147350396334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.22068161413799606 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_cv",
            "value": 0.0006986543091189969,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007079224514277542 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_mean",
            "value": 6942.826347031948,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6942.513934881783 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_median",
            "value": 6942.275848719406,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6941.919257494343 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_stddev",
            "value": 1.27490440796504,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.246540760775808 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_cv",
            "value": 0.0001836290214157611,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00017955178375843393 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_mean",
            "value": 27582.633366169146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27581.616194491544 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_median",
            "value": 27581.773828756122,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27580.660427911913 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_stddev",
            "value": 3.8910340111330775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.132702915600841 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_cv",
            "value": 0.0001410682569527802,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014983541524394797 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_mean",
            "value": 110174.774791502,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110169.73013375273 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_median",
            "value": 110170.9040125848,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110163.93406766537 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_stddev",
            "value": 13.985674597081285,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.209665673533555 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_cv",
            "value": 0.00012694080494875698,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001289797629192897 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_mean",
            "value": 3640.8437015267023,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3640.698928970834 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_median",
            "value": 3640.9402273142114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3640.7510676480138 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_stddev",
            "value": 0.6673571534755585,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6357719907933748 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_cv",
            "value": 0.00018329739153474727,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001746291036960579 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_mean",
            "value": 14394.357169582538,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14393.723401106143 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_median",
            "value": 14393.973891412985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14393.390292540062 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_stddev",
            "value": 3.7129307658322346,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.723830447177508 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_cv",
            "value": 0.00025794349286248233,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002587121027274524 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_mean",
            "value": 57414.02296533069,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57411.32487501008 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_median",
            "value": 57422.259650848806,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57418.54405376492 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_stddev",
            "value": 15.023171213625435,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.355013150196962 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_cv",
            "value": 0.0002616637963637758,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002674561714718531 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_mean",
            "value": 2347.0472431987314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2346.9475145460538 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_median",
            "value": 2342.1334486531528,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2341.9743274033967 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_stddev",
            "value": 11.51464021607489,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.50631941270548 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_cv",
            "value": 0.0049060112656198075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004902674363781429 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_mean",
            "value": 9192.05593812371,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9191.653238260289 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_median",
            "value": 9190.400751129066,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9189.868460447504 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_stddev",
            "value": 5.683372660813406,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.63208782091459 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_cv",
            "value": 0.0006182917835869373,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006127393707011274 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_mean",
            "value": 36581.12606640024,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36579.84328640479 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_median",
            "value": 36579.53335784815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36578.133116200785 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_stddev",
            "value": 5.600335284123955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.330746601530296 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_cv",
            "value": 0.0001530935727336142,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014572907160352743 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_mean",
            "value": 3154.1853206712503,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3154.0664388218693 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_median",
            "value": 3153.8613298751006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3153.683944146479 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_stddev",
            "value": 1.2897412351975919,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.315912262845411 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_cv",
            "value": 0.0004088983696503662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004172113328522466 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_mean",
            "value": 5091.327598686164,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5091.117560025596 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_median",
            "value": 5091.438477414007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5091.2620923201885 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_stddev",
            "value": 1.8967557837085856,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.8984446382295157 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_cv",
            "value": 0.0003725464030635253,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000372893498499369 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_mean",
            "value": 7173.895981895995,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7173.595871305934 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_median",
            "value": 7159.527289110641,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7159.186405619516 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_stddev",
            "value": 32.87169113873324,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32.83453854605252 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_cv",
            "value": 0.004582125419951456,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00457713803998762 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_mean",
            "value": 14211.36090967961,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14204.34947798631 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_median",
            "value": 14170.444682745248,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14169.577695046968 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_stddev",
            "value": 64.74577870193815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58.3413937749361 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_cv",
            "value": 0.0045559168550732285,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004107290789018724 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_mean",
            "value": 28152.865958303177,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28151.58783707634 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_median",
            "value": 28147.729533930204,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28147.00788859443 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_stddev",
            "value": 11.469207755920404,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.510128975801875 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_cv",
            "value": 0.00040739041534553855,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004088625139873194 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_mean",
            "value": 3777.4851286646176,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3777.2955384374536 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_median",
            "value": 3777.9463262959857,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3777.6377308380115 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_stddev",
            "value": 1.5286467981092489,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4903864705140513 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_cv",
            "value": 0.0004046731478859964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00039456443250150783 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_mean",
            "value": 7274.590715257432,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7274.071988949792 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_median",
            "value": 7273.332360546879,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7273.009222428892 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_stddev",
            "value": 2.9816655364489812,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9262169874977113 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_cv",
            "value": 0.0004098739919752952,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00040228045473608096 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_mean",
            "value": 2051.587560955679,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2051.473038602326 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_median",
            "value": 2047.7149526972262,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2047.56278869881 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_stddev",
            "value": 9.619069645183087,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.606079304260293 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_cv",
            "value": 0.004688598151132431,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004682527687911968 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_mean",
            "value": 3797.007628520461,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3796.7839055899262 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_median",
            "value": 3795.2907797185326,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3794.957366842648 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_stddev",
            "value": 4.205261662095484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.176265336207139 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_cv",
            "value": 0.0011075199403099707,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010999481245320577 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_mean",
            "value": 73.34550835077565,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.34031532021821 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_median",
            "value": 73.34723545416313,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.3423666806201 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_stddev",
            "value": 0.06834903266488937,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.06716931945597633 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_cv",
            "value": 0.0009318775505380562,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0009158580674585579 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_mean",
            "value": 200.81725044425215,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 200.8010773860705 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_median",
            "value": 200.74371281169158,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 200.72242848954187 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_stddev",
            "value": 0.16813238170684505,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.16638653683220267 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_cv",
            "value": 0.0008372407317344456,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008286137654147112 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_mean",
            "value": 546.184676034329,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 546.1536332552771 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_median",
            "value": 546.2500491803212,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 546.204200624517 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_stddev",
            "value": 0.13225963369821306,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.11957723642524505 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_cv",
            "value": 0.00024215185724086523,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00021894432105581837 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_mean",
            "value": 221.47105633892042,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 221.45383768574237 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_median",
            "value": 221.40084192223225,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 221.38486215619508 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_stddev",
            "value": 0.1622927368314274,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.1626249571067988 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_cv",
            "value": 0.0007327943412301626,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.000734351496484673 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_mean",
            "value": 425.94884826747136,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 425.91899841945195 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_median",
            "value": 425.9768887537868,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 425.9463234042536 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_stddev",
            "value": 0.18459160627144197,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.18158382711240573 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_cv",
            "value": 0.0004333656659062711,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.000426334180410471 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_mean",
            "value": 613.9951169284593,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 613.9546783595131 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_median",
            "value": 611.8723027923545,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 611.834457242613 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_stddev",
            "value": 4.748687704305194,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 4.762790108366469 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_cv",
            "value": 0.007734080570641566,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.007757559761728089 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_mean",
            "value": 290.98847536352366,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 290.970854756961 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_median",
            "value": 290.7401952638201,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 290.7211865392497 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_stddev",
            "value": 0.6133929469707392,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.6079644540731095 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_cv",
            "value": 0.00210796302569868,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0020894341963593696 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_mean",
            "value": 1066.0264310502475,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1065.8860094368101 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_median",
            "value": 1065.5671613394304,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1065.4873150684764 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_stddev",
            "value": 1.6950969252797052,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.5552304863789754 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_cv",
            "value": 0.001590107783359272,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.001459096444281808 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_mean",
            "value": 2294.398383713418,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2294.273544625371 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_median",
            "value": 2294.233325732923,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2294.0752671009304 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_stddev",
            "value": 1.3556706041528055,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.3374266148631615 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_cv",
            "value": 0.0005908610351959417,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005829412181456105 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_mean",
            "value": 2842.802407317036,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2842.6635552844755 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_median",
            "value": 2841.9719512195256,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2841.8028414633436 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_stddev",
            "value": 4.022968450848883,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 4.043649145782174 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_cv",
            "value": 0.001415141777175311,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0014224860125515311 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_mean",
            "value": 34.29522880001059,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.293526899995186 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_median",
            "value": 34.33675249999624,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.33651099999224 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_stddev",
            "value": 0.1313886804733358,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.1333027983308201 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_cv",
            "value": 0.0038311066894907327,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0038871125364139435 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_mean",
            "value": 36.5190898000094,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.51814689999355 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_median",
            "value": 36.61144300002661,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.607919999994465 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_stddev",
            "value": 0.16932054795442003,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.16894631776973257 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_cv",
            "value": 0.004636494197464266,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004626366125104842 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_mean",
            "value": 34.50826010000014,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.50565119999851 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_median",
            "value": 34.54615300000796,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.54574599999205 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_stddev",
            "value": 0.10592497445730842,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.10573800852652035 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_cv",
            "value": 0.003069554192252885,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.003064367860025343 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_mean",
            "value": 20.55455289999486,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.55163489999927 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_median",
            "value": 20.463851999977578,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.458807000011348 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_stddev",
            "value": 0.1987390981423782,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.19855763649827196 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_cv",
            "value": 0.009668860184374427,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00966140345838272 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_mean",
            "value": 22.775148499999887,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 22.774027699989574 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_median",
            "value": 22.718452499987052,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 22.717336999988902 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_stddev",
            "value": 0.23537707502633443,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.23463600080496558 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_cv",
            "value": 0.010334820650075481,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.010302788944314537 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_mean",
            "value": 20.566877799996067,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.56539529999668 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_median",
            "value": 20.582007999990992,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.581830999987005 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_stddev",
            "value": 0.14280568824332301,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.14440088230553072 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_cv",
            "value": 0.006943479201463935,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.007021546641778095 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Sklyvan",
            "username": "Sklyvan",
            "email": "joangraciataribo@gmail.com"
          },
          "committer": {
            "name": "Sklyvan",
            "username": "Sklyvan",
            "email": "joangraciataribo@gmail.com"
          },
          "id": "06454dad06d83b6b9770e090baf62160eedf85d48ebd2ae7f7631d948c0c9e8e",
          "message": "docs: D-215 states the measured TSan time at 6f2d69e\n\nThe TSan job passes in 34 min 51 s (tests 1937 s; the kick-band file 615 s,\nwas 1349 s). Replaces the 30 min projection and corrects the per-file split\nof the cancelled run.",
          "timestamp": "2026-12-10T11:23:50Z",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/06454dad06d83b6b9770e090baf62160eedf85d48ebd2ae7f7631d948c0c9e8e"
        },
        "date": 1796925190679,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 788.0375259827144,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 788.0106270287969 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 787.9516803378223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.9288031297809 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.6858467560988082,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6834905206098807 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.000870322457351926,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008673620598074795 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1544.863305577975,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1544.7977120592345 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1543.2215794513154,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1543.1184720880058 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 3.1767568973220865,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.1423664643929308 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.0020563352665908365,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0020341604857791492 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1530.1047124851634,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1529.939535908804 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1528.820813839829,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1528.7538645171403 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 3.9728036538987284,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.93017340609617 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.0025964259971764845,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0025688423064128456 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 876.276267240463,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 876.2148917564786 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 876.8395068523907,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 876.8121785689698 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 0.9143034091526825,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9400858150531848 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.0010433962933082432,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010728941312201045 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3714.9336213969937,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3714.7756428152798 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3713.4912355480037,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3713.4241089029774 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 3.0028199779455425,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.0769136921099642 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.0008083105336391818,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008282905854788298 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 789.21259512491,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 789.1880325638989 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 788.3815107461766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 788.3488056288668 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 1.9368987950479801,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.9433875311817235 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.0024542167814002314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002462515206760148 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2193.1820886171176,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2193.1107012179864 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2193.236695529058,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2193.1641051827023 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 1.057481308242535,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0580869163335422 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.00048216758368171606,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00048245941973923753 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 844.3639769067661,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 844.3286453113955 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 845.003962759215,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 844.9872323122478 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 1.839239791229658,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.8331675062263488 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.0021782546881825883,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0021711539889189254 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3792.4376235218797,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3792.146763312757 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3787.6598248888104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3787.590072981403 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 18.30540774854517,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17.990061340754377 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.004826818412255306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004744030878445895 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1198.5635999999915,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1198.4973341296927 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1199.2526621160373,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1199.2201331057986 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 4.208139007500175,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 4.1775388534488425 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.0035109851554812823,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0034856471804189924 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 662.9247583727506,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 662.897270955536 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 663.1500416272409,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 663.1411863765381 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 0.5085995684090817,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.5196586145773638 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.0007672055719528662,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0007839202804807144 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 595.895421251071,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 595.8763777206516 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 595.7094473007718,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 595.6830891173944 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 0.8271794888404642,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.8275894692182911 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.0013881286201256873,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0013888610123864772 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 640.364853333333,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 640.3376073059396 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 640.2975990867599,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 640.2705242009168 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 0.517341847625242,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.5069646277604485 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.0008078860745281205,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0007917145923903727 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3001.226303150183,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3001.1195041244437 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 2997.931799988858,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2997.814239299315 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 7.7648953789037645,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.807929061036754 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0025872408790878192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0026016721594412694 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1260.1232992809505,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1260.080343708272 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1254.62550526709,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1254.601574515368 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 8.181407865072641,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.180220222704774 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.006492545507047686,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0064918243217978655 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 6460.885445388036,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6460.566424028502 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 6469.8330392265425,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6469.687217381707 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 13.49690735062428,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.43921477040955 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.002089018210384578,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0020801914086705565 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1284.6765593405553,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1284.639091043354 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1284.7423917819738,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1284.730064381081 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 4.261516002804987,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.261137490812365 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.003317189818573859,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003316991924441259 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7579.223747816893,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7578.9692597943285 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7580.832197761914,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7580.489348627659 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 25.91818713445942,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25.822715392024435 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.003419636099531281,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0034071539950704575 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1088.9803847910573,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1088.9456389414574 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1090.5662120887075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1090.553725954443 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 2.932954590649409,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9354045557973816 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0026933034163073148,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0026956392044058604 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1619.3403197100165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1619.2792421757827 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1620.5089141383291,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1620.48859694752 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 2.3429592787619384,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.360301821815725 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0014468603358073022,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001457624948396331 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 4375.466676248935,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4375.293905685609 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 4374.7360421952335,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4374.604094539306 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 3.1725998613603164,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.2559985958215334 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.000725088338252451,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007441782577372521 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 10364.248416503815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10363.542988219926 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 10356.750355176873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10355.809921269181 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 20.16543763103317,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.05775312474038 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0019456729345585873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019354146692438776 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 15398.712461257604,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15397.632383003971 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 15399.17780757492,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15397.945420174447 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 2.4272766053292774,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.572674412851462 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0001576285427392832,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00016708246754164628 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 29010.14726157924,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29008.065912668924 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 29005.870287512935,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29004.784116331062 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 10.119173031888817,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.444799347377582 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.00034881494880553563,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00036006534799053744 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 37862.71084870029,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37860.3861425644 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 37909.08767389183,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37908.70160681484 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 236.52239951301166,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 236.42115837123228 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.00624684271705101,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006244552220914532 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 10815.451620073683,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10814.967990614536 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 10814.944721445925,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10814.4820240503 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 2.08838987955592,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.0443628795934936 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.00019309317381438132,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018903087659322119 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 23218.226571759304,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23217.552133752608 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 23212.392451580283,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23211.38198973671 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 12.444046468840543,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.67843494103219 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0005359602478845838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000546071130496176 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 46840.39324161898,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46838.36457860292 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 46821.53819954614,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46820.63029250737 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 71.14806743670167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 70.40153893339172 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.0015189468429459008,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0015030742334149112 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 348.8209813622983,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 348.80460349937584 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 348.7403231526566,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 348.73389878848775 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 1.7432850850108808,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.739723591598001 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.004997649734837024,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004987673826962877 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 513.9476274989463,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 513.9276435906513 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 514.8098701671795,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 514.7796183422031 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 1.6402436394030382,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6341048998755034 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0031914606696115187,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003179640014027121 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 341.94261794004507,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 341.9297564981729 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 341.4669227269745,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 341.45801494018485 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.8979857511434763,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9002745033572112 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0026261299528943945,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0026329223656263497 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 453.98740006631397,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 453.97081094594284 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 453.6906492386127,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 453.68052633896394 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.7892485022991443,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7926186586769387 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0017384810727871717,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0017459683300460496 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 383.3859752635141,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 383.37039617694916 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 383.95618121051245,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 383.9344601785657 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 1.7766755013380675,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.7764056614961574 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.004634169260148075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004633653717686214 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 455.2788016443731,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 455.26170852147425 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 455.8269607976692,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 455.8177951324721 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 1.2541160487773804,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.2600651829949179 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0027546111179518394,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002767782045819656 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 71.65393740885091,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 71.65143035740437 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 71.68548786441792,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 71.681632756934 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.16980298398266197,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.17076232646527084 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.00236976487438201,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0023832368120704863 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 88.5305998131048,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 88.52827293754068 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 88.51715669666774,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 88.5129296569653 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.03712516899196407,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03760280350594029 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.00041934844076893513,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00042475473945448116 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3774.93983663564,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3774.688504650261 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3773.812147189596,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3773.6770508154877 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 2.83196260629288,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.8265450462351143 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.00075020072606424,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007488154433810703 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3773.312047465572,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3773.097495230818 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3773.2694081889363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3773.1637099468244 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 1.3164071211953359,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4088014370967132 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.0003488731132320556,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003733806080753104 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 6023.23836219874,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6022.808940970008 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 6023.16004611573,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6023.102143182767 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 1.0490658935297081,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.072735569887142 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.00017416974564937426,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00017811216998598196 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 245.78993470478025,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 245.77489343805024 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 245.74380085432767,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 245.73839150216753 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.12520670389272395,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1272867280546558 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.0005094053344499662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005178996368347101 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 256.5453133550096,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.5370660753469 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 256.4738334080257,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.45944825090606 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.2583162799968844,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2571448332058951 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.0010069031338702497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010023691201425436 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 256.68952775763313,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.67942533346144 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 256.6922845642168,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.6826354111749 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.08162755999347253,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07831419556349596 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.0003180011304183218,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003051050759590691 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.537403265703947,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.537075005776159 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.531569050541495,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.531479837545111 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.010719212948478505,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.010426017699218672 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.00422448141900089,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004109463723177973 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 1.8640467888297754,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.863964465957451 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 1.8631707526595769,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8630337872340603 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.0018949404691297532,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0018670741829072076 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.0010165734468067578,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.001001668334888648 ms\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_mean",
            "value": 12142.861549098427,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12142.444198226529 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_median",
            "value": 12153.052460546407,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12152.68224638312 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_stddev",
            "value": 27.703972526790817,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.931118617582275 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_cv",
            "value": 0.002281502791971449,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0023002879948718865 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_mean",
            "value": 49968.35335326713,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 49966.72316673784 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_median",
            "value": 50011.58671507892,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 50009.19998576077 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_stddev",
            "value": 109.5535381843486,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110.25138498408057 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_cv",
            "value": 0.0021924584428433154,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002206496203806965 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_mean",
            "value": 9351.991828456241,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9351.704460723498 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_median",
            "value": 9348.090415382332,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9347.734291395025 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_stddev",
            "value": 21.269645527882922,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21.147735712294022 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_cv",
            "value": 0.0022743438957210853,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002261377677311449 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_mean",
            "value": 49155.14879539261,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 49153.7500035115 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_median",
            "value": 49141.35274285426,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 49140.56697337747 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_stddev",
            "value": 65.36888968425815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.94614734563314 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_cv",
            "value": 0.0013298482719756363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013212857074179172 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_mean",
            "value": 6805.161422703321,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6804.919006365999 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_median",
            "value": 6810.874433001838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6810.783567270769 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_stddev",
            "value": 17.942933651253394,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.036226533951385 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_cv",
            "value": 0.0026366653980304322,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0026504689500460635 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_mean",
            "value": 45403.418879438985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45401.61746413032 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_median",
            "value": 45392.90359021019,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45391.97864052349 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_stddev",
            "value": 28.369848902097523,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28.06968555295473 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_cv",
            "value": 0.0006248394857098495,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006182529857032355 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_mean",
            "value": 8163.396465352734,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8163.082308122519 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_median",
            "value": 8158.553031362659,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8158.2114846917775 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_stddev",
            "value": 16.712138218671193,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16.780322268833878 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_cv",
            "value": 0.0020472040393482312,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00205563555963866 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_mean",
            "value": 46571.725059855584,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46569.7896249003 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_median",
            "value": 46570.41493748446,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46569.89092843891 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_stddev",
            "value": 19.267577944679097,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.028741953719077 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_cv",
            "value": 0.0004137183649503157,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00040860699837786345 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_mean",
            "value": 6762.489535748378,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6762.199963300273 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_median",
            "value": 6759.932491814974,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6759.71627246658 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_stddev",
            "value": 12.279070775806423,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.184581893006783 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_cv",
            "value": 0.0018157618893006608,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0018018665462622798 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_mean",
            "value": 44915.05018913888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 44913.42706930801 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_median",
            "value": 44916.99320382005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 44916.66044752101 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_stddev",
            "value": 26.772116365629284,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.77534038464201 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_cv",
            "value": 0.000596061147719772,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005961544716532928 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_mean",
            "value": 10864.40319840999,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10863.990184296677 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_median",
            "value": 10870.702035492377,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10870.270436443168 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_stddev",
            "value": 34.48593722500566,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 34.42482862215955 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_cv",
            "value": 0.003174213677015659,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003168709473975669 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_mean",
            "value": 47674.505899144846,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47672.99130080216 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_median",
            "value": 47696.348783473586,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47694.68805219409 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_stddev",
            "value": 46.35097926294777,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46.49182368848839 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_cv",
            "value": 0.0009722382726105857,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009752235473360385 ns\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_mean",
            "value": 152.7429615599999,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 152.73692275999906 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_median",
            "value": 152.73245599998972,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 152.7283233999981 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_stddev",
            "value": 0.10302717874629594,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.10266016844209722 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_cv",
            "value": 0.0006745134289269702,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006721372055099656 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_mean",
            "value": 152.02554920000014,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 152.01978824000096 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_median",
            "value": 151.9439229999989,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 151.94021900000507 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_stddev",
            "value": 0.19619699636830024,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.19500201209476656 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_cv",
            "value": 0.0012905527880066364,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0012827409796605392 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_mean",
            "value": 151.51161043999767,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 151.5064977600014 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_median",
            "value": 151.58846899998935,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 151.583804400002 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_stddev",
            "value": 0.19249900126283764,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.19199997528690457 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_cv",
            "value": 0.0012705231018521317,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0012672722168724946 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_mean",
            "value": 240.53615593333006,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 240.52708426666717 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_median",
            "value": 240.2055846666637,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 240.20091633333135 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_stddev",
            "value": 0.7880653965173735,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.7877993382705115 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_cv",
            "value": 0.003276286649961278,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.003275304070942362 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_mean",
            "value": 215.52134226666345,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 215.51393493333157 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_median",
            "value": 215.69803966665785,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 215.69650833332807 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_stddev",
            "value": 0.3743910976779464,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.3749348426708329 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_cv",
            "value": 0.001737141638690772,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0017397243606860854 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_mean",
            "value": 197.54162344999884,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 197.53446739999987 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_median",
            "value": 197.29601525000362,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 197.2913589999976 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_stddev",
            "value": 0.4934498951226149,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.4923884904272174 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_cv",
            "value": 0.002497954033710346,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0024926712634415803 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_mean",
            "value": 195.13624289999711,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 195.12652239999966 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_median",
            "value": 195.08405675000517,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 195.07597375000074 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_stddev",
            "value": 0.15896426125819604,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.15500903597225565 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_cv",
            "value": 0.0008146321713268899,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007944026986474695 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_mean",
            "value": 29.62972969166629,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 29.628277283333425 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_median",
            "value": 29.640363124999663,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 29.639063458334412 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_stddev",
            "value": 0.05661811059818702,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0565082170108433 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_cv",
            "value": 0.001910854779553103,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.001907239373739439 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_mean",
            "value": 67.14947778000125,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 67.1465659200004 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_median",
            "value": 67.06370179999794,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 67.06170289999989 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_stddev",
            "value": 0.20552961088387786,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.20462233521307768 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_cv",
            "value": 0.0030607775023544503,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0030473983651951517 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_mean",
            "value": 71.63277940000171,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 71.62858983999968 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_median",
            "value": 71.2934047000033,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 71.28663039999878 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_stddev",
            "value": 0.6520316268092653,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.6503582095098481 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_cv",
            "value": 0.009102419761884176,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.009079589741506643 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_mean",
            "value": 149.3530402799979,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 149.345486200001 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_median",
            "value": 149.3802311999957,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 149.37638760000027 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_stddev",
            "value": 0.16915329487262187,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.17413508434539154 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_cv",
            "value": 0.0011325734953604135,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0011659882650366326 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_mean",
            "value": 107.97867857142884,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 107.97427651428636 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_median",
            "value": 108.07879314285174,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 108.06971014285898 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_stddev",
            "value": 0.5173626666444587,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.5158910102792228 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_cv",
            "value": 0.004791340971099389,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004777906617517033 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_mean",
            "value": 104.79257451428501,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 104.78558908571361 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_median",
            "value": 104.68779485714614,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 104.68281514286153 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_stddev",
            "value": 0.17416687870913125,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.17412573359900338 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_cv",
            "value": 0.0016620154578356058,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0016617335944599237 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_mean",
            "value": 168.8614086999991,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 168.85005524999886 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_median",
            "value": 168.75860300000056,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 168.75009249999096 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_stddev",
            "value": 0.26927518705541803,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.26872073843064165 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_cv",
            "value": 0.001594652023386913,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0015914755730033641 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_mean",
            "value": 170.00295769999528,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 169.9939975999996 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_median",
            "value": 170.01804825000022,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 170.013045999994 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_stddev",
            "value": 0.0626399410060631,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.05931779223880881 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_cv",
            "value": 0.00036846383059172406,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00034894051011368735 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_mean",
            "value": 165.73910420000004,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 165.73196755000197 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_median",
            "value": 164.97335625000176,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 164.96974900000794 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_stddev",
            "value": 1.3487332648812536,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.3486383432673572 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_cv",
            "value": 0.008137688877898818,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.008137466556417172 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_mean",
            "value": 259.84886526666367,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 259.8297673999999 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_median",
            "value": 259.6724813333253,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 259.65147199999217 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_stddev",
            "value": 0.4813023625544002,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.4850845829740951 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_cv",
            "value": 0.0018522396165189144,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0018669322912001933 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_mean",
            "value": 202.18288873333753,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 202.16858306666836 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_median",
            "value": 202.1514360000083,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 202.14584300000146 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_stddev",
            "value": 0.12067341188101091,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.12348488022671374 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_cv",
            "value": 0.0005968527437560214,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006108015318383696 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_mean",
            "value": 183.41371049999967,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 183.4033513499975 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_median",
            "value": 183.346854749999,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 183.33430674999818 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_stddev",
            "value": 0.11537962439148722,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.1189717825552737 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_cv",
            "value": 0.0006290676093785662,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006486892506573343 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_mean",
            "value": 180.85247139999865,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 180.8397149000001 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_median",
            "value": 180.86075749999964,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 180.84661825000126 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_stddev",
            "value": 0.24800255599460508,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.24415499936086738 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_cv",
            "value": 0.001371297577936261,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0013501182497211914 ms\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_mean",
            "value": 7760.703209521167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7760.152305563267 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_median",
            "value": 7762.2994851925105,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7761.7724660943495 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_stddev",
            "value": 3.5496787304288704,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.657304581811669 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_cv",
            "value": 0.00045739137737853063,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00047129288676328433 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_mean",
            "value": 17066.000268830343,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17064.87123515274 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_median",
            "value": 17050.802043110736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17049.478884598073 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_stddev",
            "value": 47.57370281205196,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47.86355315207263 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_cv",
            "value": 0.002787630497049824,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002804800135466374 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_mean",
            "value": 46576.34766877267,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46572.865101430405 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_median",
            "value": 46573.73102760513,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46572.49597605745 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_stddev",
            "value": 20.04636171709519,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.765678722407984 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_cv",
            "value": 0.00043039788906710195,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004029315929251608 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_mean",
            "value": 132.89854777166843,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 132.88853392755587 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_median",
            "value": 132.90875421960806,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 132.90090422908966 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_stddev",
            "value": 0.03988123299238293,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.04235136684440728 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_cv",
            "value": 0.00030008780126704207,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0003186984278680891 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_mean",
            "value": 175.50367752442642,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 175.48978251064958 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_median",
            "value": 175.47872863942703,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 175.46438236031548 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_stddev",
            "value": 0.07940453211741219,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.07888868096007365 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_cv",
            "value": 0.00045243799581556204,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00044953432519802847 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_mean",
            "value": 9.268399655674724,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.26784367103692 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_median",
            "value": 9.268448801483368,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.267873381009732 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_stddev",
            "value": 0.000995669263735047,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0011899249770494897 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_cv",
            "value": 0.00010742623330074389,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00012839286238374331 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_mean",
            "value": 9.262172727633377,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.261593702100786 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_median",
            "value": 9.261972494671813,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.261299646587364 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_stddev",
            "value": 0.0016427575086554215,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.001631170564024537 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_cv",
            "value": 0.0001773620031673897,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00017612201706219765 us\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_mean",
            "value": 9143.780717319014,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9143.159054027714 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_median",
            "value": 9141.035016658874,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9140.153472267591 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_stddev",
            "value": 3.9603361985493306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.343938908478778 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_cv",
            "value": 0.0004331180198851612,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004751026294970993 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_mean",
            "value": 12564.459146385325,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12563.720719362644 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_median",
            "value": 12564.987938831839,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12564.371778304368 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_stddev",
            "value": 1.1150440669687807,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.2687540608160957 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_cv",
            "value": 0.00008874588662971365,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00010098553518948798 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_mean",
            "value": 2963.3732337111355,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2963.1526828341975 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_median",
            "value": 2965.5104624412443,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2965.3870533359463 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_stddev",
            "value": 10.97820065010322,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.990208354526127 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_cv",
            "value": 0.003704629752747964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0037089578333892015 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_mean",
            "value": 527.157831289997,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 527.1189951045745 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_median",
            "value": 526.9905599503605,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 526.9650184076019 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_stddev",
            "value": 0.3993710913226577,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.39823330267795615 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_cv",
            "value": 0.0007575930160145112,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007554903283251081 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_mean",
            "value": 1125.1727118980457,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1125.128678868183 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_median",
            "value": 1120.7453379542353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1120.720325302229 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_stddev",
            "value": 10.097381918442704,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.10329725406538 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_cv",
            "value": 0.008974072879362228,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008979681563382363 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_mean",
            "value": 313.8092373563317,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 313.7983354920056 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_median",
            "value": 313.59069461374133,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 313.5844611103089 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_stddev",
            "value": 0.4064627303830723,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.40981966582545953 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_cv",
            "value": 0.0012952541926658841,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001305996939667961 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_mean",
            "value": 6985.737202134643,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6985.455358834892 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_median",
            "value": 6985.679547154714,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6985.130606952099 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_stddev",
            "value": 0.9165582666711389,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8454631738953573 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_cv",
            "value": 0.00013120422943924438,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00012103193427842226 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_mean",
            "value": 27627.23479599128,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27626.162765369598 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_median",
            "value": 27626.82515192161,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27624.93339120852 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_stddev",
            "value": 2.769193105683351,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.1506622158749615 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_cv",
            "value": 0.00010023417566513614,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00011404632060679927 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_mean",
            "value": 110165.5909376976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110161.71047829131 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_median",
            "value": 110160.03335431035,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110155.89065450573 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_stddev",
            "value": 17.780509052195693,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.00382757634431 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_cv",
            "value": 0.00016139802728649797,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00016343090079281385 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_mean",
            "value": 3686.5091261010384,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3686.359197299657 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_median",
            "value": 3686.211402352372,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3686.061299509697 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_stddev",
            "value": 0.841598604329232,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8063830525215488 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_cv",
            "value": 0.00022829147454717726,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00021874782389959258 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_mean",
            "value": 14440.448800198361,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14439.933858332359 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_median",
            "value": 14438.030015667817,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14437.509359280932 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_stddev",
            "value": 5.685902891125937,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.548773148129372 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_cv",
            "value": 0.00039374835019309324,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003842658285396183 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_mean",
            "value": 57427.491732283204,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57425.301443568955 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_median",
            "value": 57426.80306758439,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57425.728346454576 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_stddev",
            "value": 11.802977225235152,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.239879039193841 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_cv",
            "value": 0.0002055283431193294,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00019573043165022153 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_mean",
            "value": 2342.433568867902,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2342.3606912734494 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_median",
            "value": 2342.332846866834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2342.2219592774736 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_stddev",
            "value": 0.8338345414013821,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8415993077541511 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_cv",
            "value": 0.0003559693442253623,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003592953514330905 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_mean",
            "value": 9187.410882052322,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9187.140024129936 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_median",
            "value": 9186.767146641747,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9186.597424397509 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_stddev",
            "value": 2.576888611074201,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.6477638722474253 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_cv",
            "value": 0.000280480392588969,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00028820327820117017 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_mean",
            "value": 36588.07520518611,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36586.28958126419 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_median",
            "value": 36579.35725861346,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36578.38648125924 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_stddev",
            "value": 15.218390925959744,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.325995992789597 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_cv",
            "value": 0.00041593854939389217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003915673372936383 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_mean",
            "value": 3156.767470341305,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3156.6789798578147 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_median",
            "value": 3156.8356021699265,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3156.815707953724 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_stddev",
            "value": 1.146643813640008,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1303684042225426 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_cv",
            "value": 0.00036323353696876326,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00035808785481045564 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_mean",
            "value": 5088.239361045718,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5087.977109457104 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_median",
            "value": 5087.013403521695,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5086.634881103366 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_stddev",
            "value": 2.600414914857587,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.5365951852328754 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_cv",
            "value": 0.0005110637944365805,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004985468941120166 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_mean",
            "value": 7162.880068020977,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7162.515076267288 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_median",
            "value": 7160.819611338202,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7160.533964370776 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_stddev",
            "value": 3.8616534127111017,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.8604889584945354 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_cv",
            "value": 0.0005391202108704345,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005389851075198589 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_mean",
            "value": 14167.775127016448,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14167.033325911721 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_median",
            "value": 14166.144809019452,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14165.6974272826 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_stddev",
            "value": 5.046035067371214,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.852509391995599 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_cv",
            "value": 0.0003561628429398882,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00034252120965370253 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_mean",
            "value": 28310.28084747012,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28308.028391090927 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_median",
            "value": 28150.727948861062,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28148.49722602032 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_stddev",
            "value": 302.1564496984742,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 301.9130249087078 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_cv",
            "value": 0.010673029042927199,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010665279147583643 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_mean",
            "value": 3783.9103080876775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3782.05196575846 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_median",
            "value": 3779.4771201262433,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3779.2617772788517 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_stddev",
            "value": 9.664669523463143,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.127182280021893 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_cv",
            "value": 0.0025541486812745034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016200682421858624 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_mean",
            "value": 7291.246878030138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7290.9921476452655 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_median",
            "value": 7278.28046081186,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7278.21754711368 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_stddev",
            "value": 27.945555346907827,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.922549967784665 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_cv",
            "value": 0.003832753960246896,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00382973255248981 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_mean",
            "value": 2052.6882821894665,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2052.6172455666047 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_median",
            "value": 2052.49258507511,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2052.4001478292234 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_stddev",
            "value": 0.474007403901065,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.45970129451142405 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_cv",
            "value": 0.00023092030485772182,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00022395860480287842 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_mean",
            "value": 3799.958295922809,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3799.8100653034353 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_median",
            "value": 3799.515544168217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3799.4058148814684 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_stddev",
            "value": 1.1633423419914917,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.2490764958207454 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_cv",
            "value": 0.0003061460814556064,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00032872077139492494 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_mean",
            "value": 73.26630490636941,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.26119830526272 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_median",
            "value": 73.24593859190507,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.24026090594984 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_stddev",
            "value": 0.060278623748133905,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.05976435640067509 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_cv",
            "value": 0.0008227332308510291,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008157709371835639 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_mean",
            "value": 200.7498425458713,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 200.73679483944852 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_median",
            "value": 200.8098896215671,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 200.8017978784465 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_stddev",
            "value": 0.1473694083577162,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.14541677786706828 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_cv",
            "value": 0.0007340947643535128,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0007244151625683482 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_mean",
            "value": 546.3424675507051,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 546.3017397815917 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_median",
            "value": 546.3016489859623,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 546.2612418096519 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_stddev",
            "value": 0.8369149161807659,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.8397929157669598 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_cv",
            "value": 0.0015318503793650144,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0015372327316817706 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_mean",
            "value": 221.41773470291005,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 221.4014206068292 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_median",
            "value": 221.4148770543664,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 221.39655878635025 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_stddev",
            "value": 0.09667057087578343,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.09023744697787081 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_cv",
            "value": 0.00043659813883243075,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00040757392942892173 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_mean",
            "value": 426.25212903226213,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 426.2185304930079 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_median",
            "value": 426.279613511893,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 426.2436293365803 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_stddev",
            "value": 0.41839874931528903,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.41318444510056 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_cv",
            "value": 0.0009815757407832708,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0009694192428063335 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_mean",
            "value": 611.6970795454513,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 611.6597926573666 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_median",
            "value": 611.3797718531596,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 611.3387229021428 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_stddev",
            "value": 0.7776220088281234,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.782552476095539 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_cv",
            "value": 0.001271253427278041,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0012793917231272078 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_mean",
            "value": 290.682001495007,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 290.6670682724206 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_median",
            "value": 290.7421686046424,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 290.71982101327103 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_stddev",
            "value": 0.19620489108329905,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.19406541891831497 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_cv",
            "value": 0.0006749812168424513,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0006676553352663673 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_mean",
            "value": 1065.2669288753546,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1065.2302696048662 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_median",
            "value": 1065.5913313069443,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1065.572995440737 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_stddev",
            "value": 0.8651893370395263,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.8715042378083575 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_cv",
            "value": 0.0008121807911120844,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008181369443544175 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_mean",
            "value": 2279.363266233807,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2279.3028597402995 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_median",
            "value": 2280.53574350655,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2280.431811688454 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_stddev",
            "value": 1.8671648766661295,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.877121228313681 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_cv",
            "value": 0.0008191607298082182,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008235505958727913 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_mean",
            "value": 2823.097683870955,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2823.0077903226597 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_median",
            "value": 2823.5148830645126,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2823.438616935444 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_stddev",
            "value": 1.8102199404145654,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.8687242784815503 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_cv",
            "value": 0.0006412176067292299,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0006619621401285476 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_mean",
            "value": 33.96957559999123,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 33.9668715000073 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_median",
            "value": 33.96992099999352,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 33.965895499989074 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_stddev",
            "value": 0.026779976363985693,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.025349869586922223 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_cv",
            "value": 0.0007883518086694202,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007463115814748135 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_mean",
            "value": 36.27352490000818,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.271025399997825 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_median",
            "value": 36.274764500006995,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.27469799999972 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_stddev",
            "value": 0.023610446755984105,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.02180685036202204 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_cv",
            "value": 0.000650900259102715,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006012195718630923 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_mean",
            "value": 34.231128499999386,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.23134800000299 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_median",
            "value": 34.24311149998971,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.24304300000358 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_stddev",
            "value": 0.025431510966886024,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.025389873398819283 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_cv",
            "value": 0.0007429352195293963,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007417140978151684 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_mean",
            "value": 20.075545200000988,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.075709499997178 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_median",
            "value": 20.06118349999042,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.061363499991103 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_stddev",
            "value": 0.029247976409989933,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.029196954726886944 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_cv",
            "value": 0.0014568957464721056,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0014543423597004653 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_mean",
            "value": 22.305504100000917,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 22.30406280000352 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_median",
            "value": 22.307840499991016,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 22.30406300000709 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_stddev",
            "value": 0.021422767750709913,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.020239254372892097 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_cv",
            "value": 0.0009604251782280515,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009074245600173301 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_mean",
            "value": 20.2491866999992,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.248630200006804 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_median",
            "value": 20.24379249999697,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.243934500001615 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_stddev",
            "value": 0.024327843568953664,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0229451720592903 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_cv",
            "value": 0.0012014232437767302,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0011331715692690458 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Sklyvan",
            "username": "Sklyvan",
            "email": "37016233+Sklyvan@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "192d4db068c4de8dd4b8b99e353db37f1ddf137af0add4fec43b1903c6316374",
          "message": "feat(dsp): SIMD layer, comb filter, allpass disperser, phaser, resonator bank and ring modulator (P3) (#6)\n\nSIMD kernels with runtime dispatch and AVX2 symbol isolation (D-028), double-precision disperser cascade with an exact-zero float flush (D-175), comb filter with Thiran fractional delay, phaser with a dry tap from the chain input (D-164), resonator bank with an off-thread whole-bank solve published through a triple buffer and a float-checked resolved flag (D-176), ring modulator, and the D-051 state flush pinned per site (D-189). Evaluated: P3-DSP-007, 008 and 009 pass; 010 and 023 pass on merit and wait on their dependencies.",
          "timestamp": "2026-12-08T16:31:33Z",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/192d4db068c4de8dd4b8b99e353db37f1ddf137af0add4fec43b1903c6316374"
        },
        "date": 1797190627351,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 708.7818289560056,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 708.577155979287 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 708.5954864628333,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 708.2976677660631 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.6914106621722685,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7635238535805644 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.0009754915178774775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001077545115782541 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1264.2675891854376,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1263.9914004976113 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1263.1937740815988,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1263.1236787843557 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 2.590251000642465,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.566092142994406 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.00204881547450833,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002030150001008061 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1277.7924876916209,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1277.5559234578645 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1266.9082797879023,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1266.6794658154754 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 15.245747419081662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.292782382861896 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.011931317147296477,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011970342825752841 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 762.4537317460962,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 762.385508351766 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 762.5222332392673,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 762.4399206772956 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 1.9098463371308985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.9071448686333987 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.0025048685023249303,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002501549213279955 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3161.9044616160513,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3161.650913217335 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3162.6067086350386,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3162.3776567959926 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 13.264736267550353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.23557241327317 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.004195173013156362,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0041862851961111955 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 710.0891476986924,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 710.0313089697232 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 709.4853361913054,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 709.4397634683486 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 2.4771762607886276,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.4817514239729817 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.003488542627100889,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003495270409376845 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 1825.3211811917085,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1825.1975276898731 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 1819.501610905217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1819.3734021069308 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 9.606938824757156,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.612860507772401 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.005263149808235401,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005266750782825826 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 737.315496003271,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 737.2463706745721 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 734.3863419693486,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 734.3507307261165 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 7.844528382792864,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.839443578380843 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.010639310343150661,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010633410878927545 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3174.4892988494707,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3174.241638209777 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3173.8592665151814,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3173.6108503507817 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 2.144170182783512,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.1120589142645936 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.0006754378361144965,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006653743334599321 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 965.1658733793136,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 965.089726068968 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 965.0813406896586,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 965.0316165517297 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 0.38339512026324585,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.40500086942600555 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.0003972323626827719,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0004196510008200658 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 572.5923500408175,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 572.552775020408 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 572.7256130612266,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 572.6732922449008 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 0.5107444759989929,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.5017419821123693 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.000891986202684308,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008763244263281847 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 534.70849383092,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 534.6776484386905 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 533.5669504950523,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 533.5396694592558 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 2.677197756325036,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.6832074258604894 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.0050068360372288985,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005018364679533004 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 552.3857546961273,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 552.344182004739 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 552.5792123125486,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 552.5420923441241 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 0.37702898656892614,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.3847027766366754 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.000682546541730305,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0006964910452037219 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 2637.544886179777,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2637.369289987583 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 2637.2655453963744,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2637.016875493852 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 2.9996544982822,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9829171461304624 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0011372904074542223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001131019898295891 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 821.0047594738387,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 820.9523796203706 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 818.2638223577229,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 818.2172567640346 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 4.518147388932609,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.522405586388267 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.005503192687735665,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005508730711615141 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 5592.877131368591,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5592.463193502577 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 5578.751160823996,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5578.410756171106 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 25.47883112569886,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25.426207149067448 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.004555585707899169,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004546513096162719 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 871.1740380859192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 871.1217985387196 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 870.9978939740928,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 870.9523426919359 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 1.2243093304530208,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.2332159965818081 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.0014053556200354469,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014156642603255828 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 5918.164741092936,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5917.788131249244 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 5917.347783566909,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5917.110459136356 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 4.156008620594432,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.206250547873319 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0007022461865140512,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000710780861799015 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1482.8018252024165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1482.699395333008 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1477.0688699004463,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1476.9460005537298 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 15.327714812020437,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.306289308525702 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.010336994837410627,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010323258616483064 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1358.269963032138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1357.969169424395 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1358.8976060016487,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1358.4781118490712 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 2.6751090905608277,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.5472843277066493 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.001969497348368832,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0018758042414073152 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 3774.3160096835427,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3774.0763027783614 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 3774.5129159051007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3774.1628034874057 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 1.0229255216148858,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0264075168986326 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0002710227545839896,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002719625769471122 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 8985.028203482081,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8984.534808176271 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 8984.544527759104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8984.140786297565 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 1.3843151151478843,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1797872811340324 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.00015406908957852836,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00013131311818842092 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 13618.434686389917,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13617.587230407842 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 13598.470522004372,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13597.745093471542 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 45.09160056703784,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45.05429582454989 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0033110707364996787,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0033085373394153407 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 25757.42326026179,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25756.18313962043 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 25749.06054141523,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25747.07308371364 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 29.696017219898504,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29.42441274396372 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0011529110237402176,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011424213201334363 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 31971.16662709994,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31969.26230825412 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 31903.143033235403,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31901.249589116273 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 158.4000926940788,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 158.42317628330972 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.004954467084094862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004955484263470369 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 9970.297933290653,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9969.666564255745 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 9962.780172107205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9961.891430197047 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 17.19220470540801,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17.325258706973205 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0017243421230175617,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0017377972066878818 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 21314.275077805687,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21312.950900103708 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 21314.823915298657,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21313.716391041697 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 6.056168700665784,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.900325763841334 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.00028413674303059006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002768422726396195 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 48435.493910034114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48431.98643598602 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 48445.42920415268,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48441.500692041685 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 35.32794672715903,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35.11662018771845 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.0007293813663339217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007250708214112408 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 261.09921751920626,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 261.08107232720727 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 261.0620101095292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 261.03988300119966 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.11786499065720417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1207760789547369 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0004514183986343588,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004625999038466138 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 421.14982087831584,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 421.121822615036 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 421.1784110952557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 421.14771260800825 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 0.13261115545939978,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1344344176450391 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0003148788124445518,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003192292833704105 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 278.028277188686,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 278.0085965693207 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 277.91817957808826,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 277.9052314674972 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.1941046506393896,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.19157874462716382 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0006981471546782955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006891108656037339 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 385.9690307930204,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 385.94267002340865 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 385.9571595819828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 385.9278740084436 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.1169897239193934,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1040811593935446 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0003031065048898451,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00026968036311515324 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 311.8221540307255,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 311.8007001033101 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 310.91120516324446,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 310.8832636829177 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 2.103664727047108,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.0962032455764943 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.006746360705467459,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0067228946082608255 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 421.6215562158557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 421.59585164627134 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 421.4027461288786,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 421.3669810379196 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.8528152878724903,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8474879654124914 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0020227032401442923,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0020101904753169943 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 52.402922280711365,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 52.39968018246115 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 52.29365948185303,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 52.29063152061612 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.3090934191979455,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.30832434412980675 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.005898400427789073,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005884088281764111 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 64.34627890703256,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.3419917994547 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 64.32554155413578,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.32125285265238 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.15850301572121944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1588938964635196 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.002463281768790771,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0024695209461151036 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3354.6616594238403,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3354.4032734259504 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3354.4883067975074,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3354.2863624821352 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 0.9079240655665618,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8979971138752061 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.000270645495057912,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002677069632590882 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3360.5094900517615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3360.2612503534974 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3354.91198730769,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3354.6942994501323 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 11.027503333610868,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.06704476042638 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.0032814974533641366,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0032935072412188593 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 4722.450262260179,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4722.0308725375235 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 4720.519463883711,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4719.966182597675 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 5.124305936747609,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.1800196445867925 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.0010850947394192565,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010969897877442624 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 211.502908532738,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 211.47817455781518 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 211.44416044842774,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 211.42900684476294 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.27656568783628666,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2623184799787763 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.0013076212036747371,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00124040450286307 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 225.53086648902095,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 225.5023442633949 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 225.5395326677652,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 225.51157507028785 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.0386230769692747,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03747770491399617 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.00017125406189646733,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001661965202021175 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 214.5345401932754,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 214.5134414499948 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 214.5953864122188,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 214.5731341037881 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.4689323772463842,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.46502146280853207 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.0021858129549858045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0021677963845306777 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.510451142652316,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.510207296057313 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.5092723655913565,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5090614982078163 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.0033773944754971136,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0033480004478573717 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.0013453336805148352,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0013337545680454153 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 2.0392159098266007,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.0390133531791936 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 2.0328425202312426,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.0325747630057927 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.01528808247465834,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.015249240354285789 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.007497039622429348,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0074787349138785405 ms\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_mean",
            "value": 448.34415153123064,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 448.3007734385127 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_median",
            "value": 448.2035912890973,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 448.1395830920061 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_stddev",
            "value": 0.46507499758759485,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4715626462650991 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_cv",
            "value": 0.0010373169717932606,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010518889866019312 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_mean",
            "value": 947.0207068629636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 946.9191085732891 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_median",
            "value": 947.0770377787478,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 946.9576315219958 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_stddev",
            "value": 0.3254690870906951,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.32490851928598674 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_cv",
            "value": 0.0003436768433172089,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003431217263906758 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_mean",
            "value": 272.5038220006676,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 272.47695998064455 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_median",
            "value": 272.49237688602864,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 272.4723495107369 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_stddev",
            "value": 0.08589322708105854,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08176590335264658 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_cv",
            "value": 0.00031520008215095094,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00030008373316575037 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_mean",
            "value": 6064.555946945731,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6063.94544351934 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_median",
            "value": 6063.689826646508,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6063.207114329948 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_stddev",
            "value": 1.862926707161281,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.717768533383134 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_cv",
            "value": 0.00030718270611379214,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00028327572359987966 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_mean",
            "value": 24121.31160274293,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24118.778248733546 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_median",
            "value": 24121.413005272203,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24119.14566318594 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_stddev",
            "value": 3.528836308987742,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.83766210819443 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_cv",
            "value": 0.00014629537427751082,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00011765364227532682 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_mean",
            "value": 96354.12287995656,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 96345.16233480096 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_median",
            "value": 96351.21792400889,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 96342.51734581267 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_stddev",
            "value": 19.825876142642034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.411089027102843 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_cv",
            "value": 0.00020576053779600313,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002014744545206017 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_mean",
            "value": 3234.3455125983705,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3234.0591228969706 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_median",
            "value": 3234.1854244353094,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3233.8670437164774 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_stddev",
            "value": 0.6189168706917785,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6131575198613669 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_cv",
            "value": 0.0001913576852816075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018959378804185847 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_mean",
            "value": 12814.57495652824,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12813.263170611208 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_median",
            "value": 12815.750626910392,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12814.335529808199 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_stddev",
            "value": 2.551328459158917,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.218137801142606 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_cv",
            "value": 0.00019909583172395212,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00017311263895915114 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_mean",
            "value": 51131.91657050973,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51127.09271890669 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_median",
            "value": 51134.737603152906,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51133.065946104165 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_stddev",
            "value": 9.715822913509587,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.702383541481263 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_cv",
            "value": 0.00019001483936381875,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018976990525990423 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_mean",
            "value": 1889.5328461480196,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1889.331039712426 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_median",
            "value": 1889.6558974967702,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1889.383156485792 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_stddev",
            "value": 0.37159661267152755,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3824886501906802 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_cv",
            "value": 0.00019666057323589804,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00020244660260750204 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_mean",
            "value": 7431.636542097799,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7430.790021033004 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_median",
            "value": 7431.22535001812,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7430.650459963117 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_stddev",
            "value": 1.6410564843898943,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5188674346791398 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_cv",
            "value": 0.00022082033682538753,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00020440187791337857 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_mean",
            "value": 29617.967442843063,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29615.007133499537 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_median",
            "value": 29587.45509867706,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29583.589950555062 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_stddev",
            "value": 66.19448282106214,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 66.56979824815758 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_cv",
            "value": 0.002234943466286289,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002247840020705448 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_mean",
            "value": 2759.0674308200505,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2758.7953038870155 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_median",
            "value": 2759.0480967139006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2758.7653047544895 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_stddev",
            "value": 0.20496080389661345,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1847104640841175 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_cv",
            "value": 0.0000742862612225809,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00006695330524300551 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_mean",
            "value": 4523.671514133413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4523.399304797271 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_median",
            "value": 4523.484509772352,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4523.2292036827 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_stddev",
            "value": 0.5025431222210804,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4844203913134086 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_cv",
            "value": 0.00011109186877317974,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00010709211340233854 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_mean",
            "value": 6447.432770569152,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6447.012796741348 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_median",
            "value": 6447.061615305218,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6446.568361102835 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_stddev",
            "value": 2.058199198642759,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.121307044253749 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_cv",
            "value": 0.0003192277099868185,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00032903720081430064 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_mean",
            "value": 12441.450755812933,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12440.525821979787 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_median",
            "value": 12441.255324440033,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12440.347141055565 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_stddev",
            "value": 1.1772374030005637,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.2038551886877848 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_cv",
            "value": 0.00009462219688893846,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00009676883484786683 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_mean",
            "value": 25053.60042132318,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25051.94571357141 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_median",
            "value": 25001.763951868925,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25000.253793693675 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_stddev",
            "value": 102.64626369480649,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 102.81136616058347 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_cv",
            "value": 0.00409706636845074,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004103927388956754 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_mean",
            "value": 3222.8136163166864,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3222.5816027041737 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_median",
            "value": 3220.783513072048,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3220.714221987242 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_stddev",
            "value": 6.166975444889685,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.175213656717421 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_cv",
            "value": 0.0019135377279241622,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019162318966680619 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_mean",
            "value": 6371.126241482607,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6370.644987735081 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_median",
            "value": 6362.218415553781,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6361.821586263451 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_stddev",
            "value": 21.553962609118724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21.420029137865935 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_cv",
            "value": 0.0033830694593336074,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0033623014905247886 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_mean",
            "value": 1685.1881376888152,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1685.0668661599188 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_median",
            "value": 1684.4314129702402,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1684.2315669200918 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_stddev",
            "value": 1.7469850918562777,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.7752969375948626 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_cv",
            "value": 0.0010366706558071405,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010535468789084723 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_mean",
            "value": 3259.238264815086,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3258.991034909222 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_median",
            "value": 3254.697425860424,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3254.459449282093 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_stddev",
            "value": 10.713657535435349,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.765955397456093 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_cv",
            "value": 0.003287166099850387,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0033034627227061324 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_mean",
            "value": 61.20835916376289,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 61.20322393728189 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_median",
            "value": 60.99381358885135,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 60.99200574912844 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_stddev",
            "value": 0.421525496282225,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.4225118852727315 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_cv",
            "value": 0.006886730865541322,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0069034253114787095 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_mean",
            "value": 166.8038200904525,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 166.78780371340025 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_median",
            "value": 166.62581671030168,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 166.61116377053003 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_stddev",
            "value": 0.3899043941904789,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.3905461339627124 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_cv",
            "value": 0.0023375027860815536,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0023415748949713803 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_mean",
            "value": 449.0297893521415,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 448.98223296984906 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_median",
            "value": 449.0494015394344,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 449.01371007054667 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_stddev",
            "value": 0.1773764682193141,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.17440301273855077 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_cv",
            "value": 0.0003950216053042543,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0003884407888146046 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_mean",
            "value": 183.60083965382177,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 183.5831499082114 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_median",
            "value": 183.59902963546358,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 183.58615997901867 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_stddev",
            "value": 0.053455184172232814,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.049167169866715724 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_cv",
            "value": 0.0002911489090846329,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0002678196222872225 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_mean",
            "value": 351.09143082330405,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 351.0585906626552 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_median",
            "value": 351.1008002008056,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 351.0560647590379 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_stddev",
            "value": 0.0442996406917598,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.033523943584264526 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_cv",
            "value": 0.00012617693513019618,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00009549387047041069 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_mean",
            "value": 501.94508452721914,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 501.89462063037826 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_median",
            "value": 502.0337127507088,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 501.9793481375474 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_stddev",
            "value": 0.2099673669643737,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.195039842937926 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_cv",
            "value": 0.00041830744724224463,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00038860715959249863 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_mean",
            "value": 239.8868665526662,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 239.86266470588208 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_median",
            "value": 239.5274062927634,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 239.51181634746035 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_stddev",
            "value": 0.8069991470288576,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.8123945054148358 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_cv",
            "value": 0.0033640822385400744,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.003386915201709229 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_mean",
            "value": 874.3999737171367,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 874.314137922411 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_median",
            "value": 874.3804330412999,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 874.2758648310377 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_stddev",
            "value": 0.26469281627565533,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.25965454032189256 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_cv",
            "value": 0.00030271365991747144,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0002969808322428557 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_mean",
            "value": 1890.0059389189312,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1889.828430810796 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_median",
            "value": 1890.7303891892668,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1890.4554243243406 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_stddev",
            "value": 1.0749045538983273,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.0241238370653465 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_cv",
            "value": 0.0005687307810858861,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005419136575408409 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_mean",
            "value": 2349.7634838926597,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2349.5403194631126 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_median",
            "value": 2348.2126208053664,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2347.901389261754 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_stddev",
            "value": 3.382199643221714,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.3744580877031845 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_cv",
            "value": 0.001439378757226537,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0014362205490792655 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_mean",
            "value": 30.660005999999385,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 30.658019399993464 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_median",
            "value": 30.64535600000795,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 30.64458449998142 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_stddev",
            "value": 0.03701827929108696,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.037571150239815054 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_cv",
            "value": 0.0012073800406656055,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0012254917628443758 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_mean",
            "value": 32.362845599999446,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 32.358438099993236 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_median",
            "value": 32.355866000017386,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 32.35237799998458 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_stddev",
            "value": 0.021135875548457552,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.020204182263594446 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_cv",
            "value": 0.0006530907637015057,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006243868199435332 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_mean",
            "value": 30.796361899996327,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 30.790072700000337 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_median",
            "value": 30.77959849997569,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 30.76791249998223 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_stddev",
            "value": 0.04969162993257506,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.05340187192861793 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_cv",
            "value": 0.0016135552015506412,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0017343860291897698 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_mean",
            "value": 18.275640799993198,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 18.27278640000145 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_median",
            "value": 18.26776900000482,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 18.267210000004752 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_stddev",
            "value": 0.01627450206381005,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.015640663833712647 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_cv",
            "value": 0.0008905024038235696,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0008559539575043357 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_mean",
            "value": 19.921684700005926,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.9202922999973 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_median",
            "value": 19.91508349999549,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.914614000015263 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_stddev",
            "value": 0.019855436480907998,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.01939576160996106 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_cv",
            "value": 0.0009966745674326474,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009736685244304214 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_mean",
            "value": 18.3890902000087,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 18.386819799997056 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_median",
            "value": 18.36929749998717,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 18.368806000012228 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_stddev",
            "value": 0.041439235592326026,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.04156794669378749 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_cv",
            "value": 0.002253468504510703,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.002260746945145682 ms\nthreads: 1"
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
          "id": "ac552ec2682c26e1b1ee882751b9c0964cc8e887847444b22630527a00d6b6c1",
          "message": "feat(dsp): shapers, drawn curve, automation lanes and parametric EQ (P3) (#7)\n\nWaveshaper set (diode, half-sine, inflator, rounded wavefolder, bitcrusher, selectable waveshaper) with closed-form antiderivatives, a drawn transfer curve built off the audio thread and handed over through a triple buffer, sample-accurate automation lanes, and a parametric EQ with static biquad and swept SVF bells. Second-order ADAA reads tanh and the waveshapers from generated tables with committed reference fixtures, checked by a benchmark gate and kick-band aliasing grids. Decisions are in docs/DECISIONS.md, the last one is D-227 (DC is measured after each asymmetric stage).\n\nEvaluated: P3-DSP-001, 002 and 004 pass. P3-DSP-003, 005 and 027 pass on merit and wait on their dependencies. The bitcrusher below 8 bits stays an open entry in docs/BLOCKERS.md.",
          "timestamp": "2026-12-17T20:37:34+01:00",
          "tree_id": "1a9f69d0c4c069d29bdac69080af828431de2bfa528685873ecb9154a0ef37b1",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/ac552ec2682c26e1b1ee882751b9c0964cc8e887847444b22630527a00d6b6c1"
        },
        "date": 1797538379141,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 832.5908103657724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 832.4715007687489 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 831.8113824668301,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 831.7413124252605 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 2.5128068427347054,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.500953307197627 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.0030180573835913256,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003004250962210853 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1431.6794057293619,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1431.5326889565654 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1424.6163013207686,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1424.520455026628 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 17.024639724942055,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16.974678787466463 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.01189137711753906,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011857695544374328 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1427.5041224144493,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1427.4338906955638 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1427.3569877565203,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1427.3330268214843 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 0.9938827359273132,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9957218555884533 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.0006962380845852002,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006975607501537287 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 894.1356663498966,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 894.0962930182175 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 893.8710326418504,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 893.8436629067767 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 0.9572230161276727,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9546081485162977 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.0010705567982041422,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010676793494958014 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 4203.087002920275,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4202.916104841912 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 4203.361965365159,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4203.296325005123 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 0.8359881092527954,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8420161845361289 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.0001988985973100145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00020034094508003517 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 831.1932455003998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 831.1547971206359 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 831.0483282797413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 831.0387406816892 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 0.264479758592549,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.24879863220978 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.0003181928631209284,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002993409086630932 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2437.221700130519,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2436.9796995195657 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2432.407450220776,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2432.3856640006625 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 9.91572751502709,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.595860767992361 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.004068455288452454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003937603899566386 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 850.5572343831521,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 850.5096469381335 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 850.5730609675168,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 850.5325780310841 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 0.8986174927019798,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.897349123086428 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.0010565044377685911,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010550722455846544 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 4247.447814285641,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4247.216168031906 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 4247.558242198667,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4247.26145989567 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 2.525683921306588,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.4966740396432727 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.0005946356569259866,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005878377602805633 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1077.4612515337471,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1077.4071671779132 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1077.3562592024605,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1077.2912438650305 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 1.5525353950670353,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.548971719350604 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.001440919933646828,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0014376846252172934 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 672.980623846155,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 672.941871538462 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 673.0124394230768,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 672.9515548076968 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 0.6722923292285832,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.678451463873575 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.000998977244525053,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0010081873228106866 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 623.8684897229648,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 623.8280132260937 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 623.9398114387739,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 623.8900848972255 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 0.28673128318051666,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.28304960821612735 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.00045960212433207305,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00045373019841214116 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 630.4817738738691,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 630.4442886486474 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 630.3608630630663,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 630.3240522522503 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 0.5431207690417935,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.5315239054257856 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.0008614376997842406,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008430941718341251 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 2973.2900410269513,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2973.117520619205 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 2966.351888508275,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2966.1652751342995 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 16.23840844552205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16.31970777843652 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.005461427651341216,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005489089370082367 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1215.380334271909,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1215.317779112519 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1215.701467560574,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1215.6062115273094 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 1.8191753517935445,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.8393061106634552 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.001496795118775184,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0015134363557213826 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 6341.943211151287,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6341.68522131347 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 6332.894981387506,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6332.6658877446125 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 22.81862747340745,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22.819941228312672 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.003598049795413583,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0035984033315968147 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1320.2798057901189,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1320.2352871133432 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1319.715107975998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1319.6827792285123 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 1.6705381508020636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.688902559757193 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.0012652909962538835,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012792436138030592 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7173.513362381241,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7173.175693629537 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7179.584546781111,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7179.543015745051 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 14.6341333640645,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.784078060863468 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0020400231552934215,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002061022717454577 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 969.3763162735919,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 969.330746131571 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 968.6428463737554,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 968.5929230713851 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 3.3488754882504175,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.3363814629980526 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.003454670216334487,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0034419432957357074 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1352.7310492852798,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1352.6513760120802 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1352.127124390719,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1352.0512152761062 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.2595016668866843,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.2287065452154133 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0009310806220882905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000908368975927793 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 3759.3915200111633,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3759.1959864964288 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 3758.8748396584683,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3758.692868758734 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 2.881779817185328,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.818177454382144 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0007665548538495323,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007496755860842164 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 8842.761881901179,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8842.388152209583 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 8839.386550269079,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8838.72811228743 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 6.42832196069927,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.546317926249126 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.000726958618421736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007403336987206671 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 16971.357890647865,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16970.714149752333 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 16972.761071185763,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16971.622074390445 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 5.343332936692127,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.473598919836098 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.000314844161034197,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00032253203203684745 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 31132.351499556196,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31126.937817213842 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 31062.641437444756,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31061.03287488907 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 154.93268755660884,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 146.04167271479872 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.004976581597404149,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004691809826343876 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 39345.76324719067,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39343.78659550547 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 39345.0179213477,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39343.446011236214 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 17.668388420350922,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16.849733395686513 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0004490544079510889,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00042826923521416667 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 10052.2991729129,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10051.746968783238 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 10051.341446253773,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10050.628643634609 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 6.228763714115372,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.122053351060445 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0006196357278043918,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006090536669967051 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 21337.029999392027,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21335.993299689846 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 21348.407277922815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21347.977108287065 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 20.646733121074732,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.801554566786336 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0009676479398333806,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009749513076144771 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 47877.22450154116,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47874.49655361416 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 47883.94477560729,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47879.87975334067 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 20.345918212563852,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.84224053770733 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.00042496026919665997,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00043535163893298215 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 368.6233185697129,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 368.60458145270695 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 368.61920730179656,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 368.5908996662973 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.27694180149912256,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2772859664402364 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0007512867134224666,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007522586001167568 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 482.4661226275681,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 482.4413321115142 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 481.9476358928217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 481.9345729004087 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 1.3658286890267246,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.3782101992156852 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.002830931800119475,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0028567415506951586 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 422.6893739020205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 422.6595143831684 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 422.61140269855485,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 422.5873035708837 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.198111376579606,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.20909660621270515 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0004686925880127005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004947164303585164 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 346.04063187538503,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 346.02212196692017 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 346.26240103153765,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 346.25154033344637 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.4770882957279793,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4803022189954552 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0013787060009177957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00138806795434129 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 435.5254113053362,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 435.50165670546403 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 435.42993953373787,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 435.416635459888 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.41315330703785175,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.418303887443398 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.0009486319197760886,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009605104389449034 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 385.7074356241402,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 385.6875236461429 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 385.46864670297987,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 385.44956187195737 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.4844918354429314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4791723949600223 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.001256112251657636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012423850023202956 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 79.15651149249177,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 79.15163532409056 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 79.17049338996199,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 79.16711995149949 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.08517655898417556,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08742200606308961 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.0010760524608547815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001104487679946669 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 90.2915957116461,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 90.28741500563281 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 90.28166076800673,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 90.27867449422479 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.19755842823147007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.19540698990081298 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.002188004616314344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0021642771574379664 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 4645.145132743362,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4644.939649071601 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 4644.692057970215,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4644.590922066845 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 0.9318676254323852,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9781405701141799 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.0002006110893852818,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002105819760886848 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 4645.724250789683,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4645.550200408763 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 4645.789199161061,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4645.5516815756755 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 1.1390892750877775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.178401565275197 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.00024519089244140013,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000253662432745105 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 138370.00839574405,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 138244.30953882626 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 138148.00374457933,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 138140.24733938155 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 556.2278017178145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 343.6356629131151 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.004019858119304146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0024857128952320757 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 297.1177301774708,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 297.10030588072345 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 297.09007336639445,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 297.072729093372 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.10471068528040117,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.09817331996020172 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.00035242153074424955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00033043829985020365 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 304.3128943712675,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 304.3019953519619 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 304.2974140123809,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 304.282984657999 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.0820461767847816,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08493317583505683 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.0002696112399518757,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002791081791521655 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 321.40966420507095,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 321.39743007987437 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 321.3973502841099,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 321.3757373983756 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.07248143544586187,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07301213594247766 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.000225511064283419,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002271708766443233 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.341629049999976,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.3415032699999943 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.3414925366665784,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.3414187599999536 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.004148742715708031,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004202524323534579 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.001771733535552129,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0017947975462509558 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 1.8209726997402669,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8208639932467652 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 1.8191586441558574,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8190879714285966 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.004292626860447983,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004269453374811403 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.002357326313052501,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0023447404038115893 ms\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_mean",
            "value": 11793.03034825873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11792.49049311262 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_median",
            "value": 11813.881409280026,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11813.632991505081 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_stddev",
            "value": 33.59634143677572,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 33.791129964925275 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_cv",
            "value": 0.002848830236558859,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0028654786692141852 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_mean",
            "value": 51134.61994896146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51132.49563251962 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_median",
            "value": 51130.172366024104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51128.764783084 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_stddev",
            "value": 36.457281020563485,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37.493534079923464 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_cv",
            "value": 0.0007129666956936858,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007332623533453752 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_mean",
            "value": 7850.2943070639985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7849.849957364693 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_median",
            "value": 7855.213984381859,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7854.968685486201 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_stddev",
            "value": 11.007906359127292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.07209758244238 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_cv",
            "value": 0.001402228493423737,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014104852503651474 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_mean",
            "value": 48101.478451595634,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48099.19122662252 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_median",
            "value": 48098.62534378534,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48097.609942243245 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_stddev",
            "value": 19.17811518477227,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.44946281957175 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_cv",
            "value": 0.0003987011585116068,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003835711651084918 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_mean",
            "value": 6081.523572829892,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6081.3105367338485 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_median",
            "value": 6082.620626556,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6082.318459738343 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_stddev",
            "value": 1.9814250496952586,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.004583768680976 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_cv",
            "value": 0.00032581063379373684,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003296302263422315 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_mean",
            "value": 45066.05297074356,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45063.80246165736 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_median",
            "value": 45070.96964814998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45068.974094600126 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_stddev",
            "value": 21.077128233702737,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.777944652148086 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_cv",
            "value": 0.000467694125495876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00046107837148955745 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_mean",
            "value": 8309.653907110642,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8309.283979484178 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_median",
            "value": 8310.620956374476,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8310.305935586202 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_stddev",
            "value": 5.92802784455192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.956503874118486 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_cv",
            "value": 0.000713390462565385,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007168492362067823 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_mean",
            "value": 47992.47363804588,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47990.2607962722 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_median",
            "value": 47987.02117453575,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47985.2149660787 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_stddev",
            "value": 31.439514386178086,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31.11594677097016 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_cv",
            "value": 0.0006550926010459798,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006483804475050319 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_mean",
            "value": 6005.067310292294,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6004.834119665822 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_median",
            "value": 6006.837478767486,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6006.484712448355 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_stddev",
            "value": 10.6016691096699,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.548983892331211 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_cv",
            "value": 0.0017654538345472546,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0017567485932347916 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_mean",
            "value": 44846.35478617618,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 44844.49894210458 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_median",
            "value": 44843.31050843223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 44840.58152208796 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_stddev",
            "value": 25.44584248746707,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24.828826502936717 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_cv",
            "value": 0.0005674004633997747,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005536649330164527 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_mean",
            "value": 10134.625037541957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10131.75442994125 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_median",
            "value": 10121.368459050505,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10120.969692156654 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_stddev",
            "value": 81.53695554419262,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 76.32432703916427 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_cv",
            "value": 0.008045384534914034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007533179723899689 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_mean",
            "value": 48133.277501031575,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48131.00531168297 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_median",
            "value": 48143.35805697048,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48142.203935600715 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_stddev",
            "value": 25.306974779358235,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25.453601242682186 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_cv",
            "value": 0.0005257687839523471,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005288400081787562 ns\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_mean",
            "value": 155.13567404000014,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 155.12578180000105 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_median",
            "value": 155.12415639999517,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 155.10993519999943 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_stddev",
            "value": 0.08328094141015077,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.08120164251584447 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_cv",
            "value": 0.0005368265031592774,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0005234567818039124 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_mean",
            "value": 153.70389099999556,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 153.69498684000177 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_median",
            "value": 153.68621279999388,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 153.67245180000282 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_stddev",
            "value": 0.15781453665952003,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.15867145125178386 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_cv",
            "value": 0.0010267439271236444,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00103237883365033 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_mean",
            "value": 152.86492456000133,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 152.8551733200004 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_median",
            "value": 152.84281159999864,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 152.8403514000047 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_stddev",
            "value": 0.045106512420381696,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.04061568507295905 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_cv",
            "value": 0.0002950743118489346,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0002657135129337796 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_mean",
            "value": 238.3457586666661,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 238.3308824666661 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_median",
            "value": 238.2016070000077,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 238.1764296666707 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_stddev",
            "value": 0.3179695649587689,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.3169940536173954 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_cv",
            "value": 0.001334068484111182,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0013300586576803844 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_mean",
            "value": 215.0846346666602,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 215.07228039999978 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_median",
            "value": 215.17513733332788,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 215.17077599999843 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_stddev",
            "value": 0.2811214773265815,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.2820742009852645 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_cv",
            "value": 0.0013070272442393,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0013115321066045889 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_mean",
            "value": 199.15148550000197,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 199.1393218000013 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_median",
            "value": 199.16195550000282,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 199.14774024999815 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_stddev",
            "value": 0.11029683943959687,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.109668792126049 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_cv",
            "value": 0.0005538338775765536,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0005507138978618751 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_mean",
            "value": 197.27537529999495,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 197.26297200000005 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_median",
            "value": 197.27205399999548,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 197.25513675000172 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_stddev",
            "value": 0.18621154184158042,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.18226801626374864 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_cv",
            "value": 0.0009439168044081029,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009239849446440895 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_mean",
            "value": 29.52422520000037,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 29.522688158333217 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_median",
            "value": 29.518218416666762,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 29.516506791666806 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_stddev",
            "value": 0.039945965713375296,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0397192958963167 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_cv",
            "value": 0.0013529894668793813,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0013453820899810354 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_mean",
            "value": 65.79031823636322,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 65.78584518181856 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_median",
            "value": 65.7987243636326,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 65.7965796363633 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_stddev",
            "value": 0.06709988562481195,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.06596617336859488 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_cv",
            "value": 0.001019905168777933,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0010027411396217214 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_mean",
            "value": 66.35243514545499,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 66.34858089090895 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_median",
            "value": 66.3599670909114,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 66.35675490909162 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_stddev",
            "value": 0.07008699090152769,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0716871116173765 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_cv",
            "value": 0.0010562836276903171,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0010804618675302976 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_mean",
            "value": 137.27502367999708,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 137.2667580399991 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_median",
            "value": 137.23501700000043,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 137.22132519999946 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_stddev",
            "value": 0.33734075427216526,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.3339801156067605 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_cv",
            "value": 0.0024574080938317157,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0024330735305152303 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_mean",
            "value": 99.2725917142853,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 99.26699939999986 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_median",
            "value": 99.22092085714343,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 99.21720557142473 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_stddev",
            "value": 0.129590240982446,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.13120216883510757 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_cv",
            "value": 0.001305397982913727,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.001321709829330328 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_mean",
            "value": 96.65912305714366,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 96.65242557142783 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_median",
            "value": 96.7021320000023,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 96.69165271428223 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_stddev",
            "value": 0.07224811290706411,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0697173669344105 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_cv",
            "value": 0.0007474526006650394,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007213204068312611 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_mean",
            "value": 173.00492109999936,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 172.99318270000018 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_median",
            "value": 172.94801424999662,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 172.93167625000194 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_stddev",
            "value": 0.28712269064055307,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.287095540149699 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_cv",
            "value": 0.0016596215229888862,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0016595771906663622 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_mean",
            "value": 174.5634716000012,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 174.549205750003 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_median",
            "value": 173.9711664999959,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 173.95326049999937 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_stddev",
            "value": 1.3910428717485745,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.3947569762789886 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_cv",
            "value": 0.007968693902559651,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.007990623447903971 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_mean",
            "value": 167.810348200004,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 167.79859009999998 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_median",
            "value": 167.8763829999923,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 167.868976500003 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_stddev",
            "value": 0.13345363747285546,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.1305684892193113 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_cv",
            "value": 0.0007952646478857151,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007781262592343517 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_mean",
            "value": 260.08819860000284,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 260.0690625333338 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_median",
            "value": 260.051611666673,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 260.029632666658 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_stddev",
            "value": 0.30993533026582465,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.3088048859989062 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_cv",
            "value": 0.0011916547230291026,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0011873956978613162 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_mean",
            "value": 206.61023599999834,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 206.59969253333662 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_median",
            "value": 206.61933533331953,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 206.61284400000568 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_stddev",
            "value": 0.09590185061259827,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.10040802310911912 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_cv",
            "value": 0.00046416795445022895,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00048600277124283443 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_mean",
            "value": 189.25356949999926,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 189.24326320000375 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_median",
            "value": 189.26922925000156,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 189.2572455000021 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_stddev",
            "value": 0.10042768586875683,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.09727293048629206 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_cv",
            "value": 0.0005306514753411677,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0005140100040628031 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_mean",
            "value": 186.74492830000133,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 186.73288545000446 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_median",
            "value": 186.68192225000269,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 186.67647750000071 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_stddev",
            "value": 0.17027535345557152,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.17041056551477934 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_cv",
            "value": 0.0009118071104026352,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009125900084717792 ms\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_mean",
            "value": 7566.925214850201,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7566.487829851736 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_median",
            "value": 7564.1987660998175,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7564.036475809614 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_stddev",
            "value": 9.121929447194253,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.002291231885978 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_cv",
            "value": 0.001205500145460977,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011897582384748746 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_mean",
            "value": 16463.61023310567,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16462.74886272625 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_median",
            "value": 16458.20308452959,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16456.89517306295 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_stddev",
            "value": 26.163294356665137,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.418511346675494 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_cv",
            "value": 0.001589158998920842,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016047448434623427 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_mean",
            "value": 47299.97765928645,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47296.95986771033 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_median",
            "value": 47282.687162528164,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47280.14018628462 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_stddev",
            "value": 41.62686408948895,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 41.98665207861401 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_cv",
            "value": 0.0008800609672447974,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008877241200290831 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_mean",
            "value": 128.05279604540436,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 128.04525294764116 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_median",
            "value": 128.03048443793134,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 128.02296246796357 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_stddev",
            "value": 0.12310365606351008,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.12527709997565048 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_cv",
            "value": 0.0009613507854983547,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.000978381447900122 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_mean",
            "value": 211.01944766214297,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 211.0078120663611 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_median",
            "value": 211.05352790346757,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 211.04061960784207 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_stddev",
            "value": 0.0876374368432302,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.08165320573331927 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_cv",
            "value": 0.00041530502431957807,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00038696769059734943 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_mean",
            "value": 7.730884771573386,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.730476753476036 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_median",
            "value": 7.729841315382693,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.729465360847487 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_stddev",
            "value": 0.002126799759439988,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0021889870408710347 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_cv",
            "value": 0.00027510431500159883,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00028316326543337045 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_mean",
            "value": 7.723508694069285,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.723119724138087 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_median",
            "value": 7.72310097655181,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.722776022069567 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_stddev",
            "value": 0.0025276259958911277,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.002358770339980856 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_cv",
            "value": 0.00032726395424815635,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.000305416777705605 us\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_mean",
            "value": 11255.247722042697,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11254.705782197749 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_median",
            "value": 11253.791065193323,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11252.94340108408 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_stddev",
            "value": 3.9413153108628407,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.799574212956066 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_cv",
            "value": 0.00035017579427807895,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003375987152828182 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_mean",
            "value": 15337.782027145591,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15336.723507005789 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_median",
            "value": 15337.577495621465,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15336.594330122889 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_stddev",
            "value": 4.629005114498514,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.6573004182897835 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_cv",
            "value": 0.00030180407482032694,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003036698429206431 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_mean",
            "value": 2551.5564244383563,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2551.3812144739322 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_median",
            "value": 2551.489219027043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2551.339759352727 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_stddev",
            "value": 1.6762305411379335,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.736395386966344 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_cv",
            "value": 0.0006569443360465377,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006805707344381975 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_mean",
            "value": 633.2027311288992,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 632.8405903071514 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_median",
            "value": 631.1092207468429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 631.0686118162405 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_stddev",
            "value": 5.398701983385061,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.701599571804258 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_cv",
            "value": 0.008526024475226187,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0074293584258277754 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_mean",
            "value": 1307.1084854781552,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1307.0430543154 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_median",
            "value": 1307.7018523197698,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1307.5982047754303 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_stddev",
            "value": 2.009651891214681,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.01656006202731 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_cv",
            "value": 0.0015374790337158032,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001542841343572679 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_mean",
            "value": 403.67005480868266,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 403.6522488742276 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_median",
            "value": 403.66903496469774,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 403.6571738733215 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_stddev",
            "value": 0.12330105233121354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.117831480132261 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_cv",
            "value": 0.00030545008444991394,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002919133498224994 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_mean",
            "value": 8373.644362991765,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8373.212927027951 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_median",
            "value": 8374.092400939016,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8373.90924009369 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_stddev",
            "value": 0.9677374804025003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1690396939090608 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_cv",
            "value": 0.00011556945082114088,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001396166207759401 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_mean",
            "value": 33324.278082452314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 33322.433076264075 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_median",
            "value": 33324.373940777914,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 33321.642959155804 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_stddev",
            "value": 6.491889252281138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.141255023279413 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_cv",
            "value": 0.00019480959906224032,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001842979175387374 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_mean",
            "value": 133139.79095401085,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 133131.41752185256 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_median",
            "value": 133109.26092740335,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 133103.1199163792 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_stddev",
            "value": 97.71608701615364,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 93.32109694220189 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_cv",
            "value": 0.0007339360105342718,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007009697536412388 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_mean",
            "value": 4436.967547738788,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4436.717468543643 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_median",
            "value": 4436.88998213344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4436.50810958044 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_stddev",
            "value": 0.4352262348765502,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4025413714380644 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_cv",
            "value": 0.00009809092137677558,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00009072954820587188 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_mean",
            "value": 17574.854649528043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17574.014541072305 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_median",
            "value": 17574.062838923688,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17573.240485037466 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_stddev",
            "value": 2.718700484864757,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.614540024410257 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_cv",
            "value": 0.0001546926298441828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001487730659548394 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_mean",
            "value": 70186.23465595116,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 70182.02585635183 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_median",
            "value": 70170.7182320455,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 70167.40713209227 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_stddev",
            "value": 54.82856694836571,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 54.437461891042275 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_cv",
            "value": 0.0007811868982163262,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007756610218471687 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_mean",
            "value": 2505.2693730765795,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2505.186579832544 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_median",
            "value": 2505.4809096112836,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2505.3775030415336 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_stddev",
            "value": 0.7935926607553361,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.776339752174182 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_cv",
            "value": 0.0003167693938559469,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003098929869830596 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_mean",
            "value": 9985.402261831961,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9985.014871189269 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_median",
            "value": 9988.79885343578,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9988.34934634429 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_stddev",
            "value": 8.378269123613064,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.22767014799741 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_cv",
            "value": 0.0008390517381195573,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008240017920992291 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_mean",
            "value": 39527.182984249535,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39525.82942471611 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_median",
            "value": 39534.27499576507,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39533.31248235642 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_stddev",
            "value": 25.984302962506895,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25.900144086565312 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_cv",
            "value": 0.0006573780624048241,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006552713621328728 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_mean",
            "value": 3615.4885574195673,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3615.3490723279015 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_median",
            "value": 3614.8604487752395,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3614.6163348813725 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_stddev",
            "value": 1.2092023752816927,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.2531087790715913 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_cv",
            "value": 0.0003344506160309134,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003466079634364939 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_mean",
            "value": 5586.226963823838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5585.93510725501 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_median",
            "value": 5585.593902973126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5585.24470091917 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_stddev",
            "value": 2.685747613684298,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.568430255166903 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_cv",
            "value": 0.0004807802531256038,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00045980309578445107 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_mean",
            "value": 7803.527457498547,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7803.145172013782 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_median",
            "value": 7804.027620365249,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7803.41668153999 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_stddev",
            "value": 3.495978497298571,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.3717958625521143 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_cv",
            "value": 0.0004479997688659663,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00043210728343811455 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_mean",
            "value": 17013.215832482423,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17012.167216304148 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_median",
            "value": 17011.739335570357,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17011.27846685043 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_stddev",
            "value": 6.540606314586117,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.152512275350621 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_cv",
            "value": 0.00038444268144171114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003616536445429579 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_mean",
            "value": 33969.880356450725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 33967.958465710806 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_median",
            "value": 33956.8854126304,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 33955.271115844094 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_stddev",
            "value": 65.86904486749333,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 66.40039685214026 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_cv",
            "value": 0.0019390425923294457,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019547950436635338 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_mean",
            "value": 4435.38757348478,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4435.149293026524 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_median",
            "value": 4434.944886478948,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4434.673487228824 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_stddev",
            "value": 1.3649109544821265,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4508146772265316 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_cv",
            "value": 0.00030773205990874616,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00032711743875401834 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_mean",
            "value": 8659.802985924518,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8659.37735302489 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_median",
            "value": 8658.647383601956,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8658.221245620694 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_stddev",
            "value": 3.2337439658774025,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.0023626277744073 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_cv",
            "value": 0.00037342003866987146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003467180728329876 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_mean",
            "value": 2338.2061258936874,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2338.0680807115323 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_median",
            "value": 2338.1259504861614,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2337.9569970821935 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_stddev",
            "value": 0.5699107095087548,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.5421300513519537 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_cv",
            "value": 0.00024373843828286477,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00023187094329048366 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_mean",
            "value": 4454.075178225956,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4453.839594154087 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_median",
            "value": 4454.147870200675,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4454.019312047947 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_stddev",
            "value": 0.644565576421139,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.5990072387944569 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_cv",
            "value": 0.00014471367245262067,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00013449232423652784 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_mean",
            "value": 75.96436974097529,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 75.95902401647382 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_median",
            "value": 75.94393822477278,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 75.94042169719427 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_stddev",
            "value": 0.03506881197573658,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.03250924084105013 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_cv",
            "value": 0.00046164816604567205,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0004279839197775843 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_mean",
            "value": 207.87438317979263,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 207.86421462109882 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_median",
            "value": 207.88622942050898,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 207.87045438335844 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_stddev",
            "value": 0.12173196998733304,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.1175503725205855 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_cv",
            "value": 0.000585603517495688,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005655151981540443 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_mean",
            "value": 565.3017179693828,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 565.2628923448912 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_median",
            "value": 565.0307542304356,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 564.9844891216862 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_stddev",
            "value": 0.48876419773974755,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.4798098478267382 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_cv",
            "value": 0.000864607663842655,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008488260140982075 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_mean",
            "value": 229.08979110820343,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 229.07442765610026 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_median",
            "value": 229.0251843739678,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 229.00687348807418 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_stddev",
            "value": 0.23117675423929085,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.23350048023854614 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_cv",
            "value": 0.0010091098041557936,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0010193214608358225 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_mean",
            "value": 440.9386386649882,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 440.91201460956455 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_median",
            "value": 440.9576379093025,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 440.94732367757234 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_stddev",
            "value": 0.2215358647684635,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.20932710312545236 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_cv",
            "value": 0.000502418806932408,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00047475935376996986 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_mean",
            "value": 633.4216796010771,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 633.3895936536745 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_median",
            "value": 633.5567715322047,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 633.5258313690205 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_stddev",
            "value": 0.3638352210809412,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.3577157159820908 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_cv",
            "value": 0.0005743965399322629,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005647641192186732 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_mean",
            "value": 299.6216690098546,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 299.61149558508674 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_median",
            "value": 299.6123227603773,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 299.5961153021863 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_stddev",
            "value": 0.057996887539405614,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.061256432795522134 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_cv",
            "value": 0.00019356706653115294,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0002044528788052657 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_mean",
            "value": 1101.0888301886748,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1101.033446855341 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_median",
            "value": 1100.999015723251,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1100.934122641528 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_stddev",
            "value": 0.7431757567717948,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.7118163024339773 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_cv",
            "value": 0.0006749462317626538,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0006464983461374349 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_mean",
            "value": 2353.2395315436706,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2353.114021476448 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_median",
            "value": 2352.1146845639014,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2351.965271812153 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_stddev",
            "value": 2.994001556096622,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.9581052821971396 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_cv",
            "value": 0.0012722893339007552,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0012571023992883662 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_mean",
            "value": 2910.5275249999354,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2910.39831750003 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_median",
            "value": 2910.7043374999366,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2910.534370833536 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_stddev",
            "value": 1.0914371972146166,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.0842317302842903 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_cv",
            "value": 0.00037499634957571505,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00037253723099167483 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_mean",
            "value": 36.743099699992854,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.74123540000096 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_median",
            "value": 36.73998149997715,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.73619549999785 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_stddev",
            "value": 0.016244586616014946,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.01721146199429279 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_cv",
            "value": 0.00044211258028451275,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00046845082390159205 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_mean",
            "value": 38.70929359999309,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 38.707140700000764 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_median",
            "value": 38.6917090000054,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 38.68165200000817 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_stddev",
            "value": 0.129463177510785,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.12981939022722486 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_cv",
            "value": 0.0033444985808474717,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.003353887367537388 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_mean",
            "value": 36.97803529999533,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.97473010000181 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_median",
            "value": 36.93390649999628,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.933524999994916 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_stddev",
            "value": 0.10908566836355423,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.11015860244215112 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_cv",
            "value": 0.002950012554170719,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.002979294294893196 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_mean",
            "value": 19.929691900000535,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.929571899996294 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_median",
            "value": 19.908739999976888,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.908670500001335 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_stddev",
            "value": 0.03529442713406422,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.03522671939408977 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_cv",
            "value": 0.0017709469524746276,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0017675602652607065 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_mean",
            "value": 21.937706900001785,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 21.934275300003495 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_median",
            "value": 21.841082500003495,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 21.835476500001505 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_stddev",
            "value": 0.17238868951755656,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.1737193161477335 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_cv",
            "value": 0.00785809976873848,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.007919993424524303 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_mean",
            "value": 20.14557470000682,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.143130300004945 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_median",
            "value": 20.084607000001142,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.081227000019908 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_stddev",
            "value": 0.10363738184646773,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.10413128946012454 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_cv",
            "value": 0.005144424191901194,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.005169568379354572 ms\nthreads: 1"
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
          "id": "9d6e4c89bcdf65d4c3a8dc9b2fc7016f5ccaa923a64ff2f4113c4049d36e6b8a",
          "message": "feat(dsp): band-limited wavetable oscillator with morph and mip crossfade (P1-DSP-005) (#22)\n\nBand-limited wavetable oscillator with per-octave mip levels, morph between sine, triangle, saw and square, and a crossfade between neighbouring levels that keeps aliasing under the live gate.\n\n- P1-DSP-005 passes (evaluator, fresh context).\n- The pure-square extreme-input bound is 4/pi + 0.001 (the Gibbs peak of a band-limited square); every other case keeps 1.2.\n- D-200 to D-209 and D-228.",
          "timestamp": "2026-12-17T22:54:08+01:00",
          "tree_id": "8562e9c8e48c804c7a5cf3b1bbb166f2a91e8c62c3ac05453f680e37540c51d6",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/9d6e4c89bcdf65d4c3a8dc9b2fc7016f5ccaa923a64ff2f4113c4049d36e6b8a"
        },
        "date": 1797547557505,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 709.1880232276549,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 709.0005483688255 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 709.0548297898421,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 708.8630303963718 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.6250994532963674,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6491210871225238 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.0008814297941065279,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009155438435357145 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1265.8092926543559,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1265.6412888134018 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1264.1577065460435,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1264.0819271193395 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 3.65531671324881,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.5844224398802367 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.002887730983222397,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002832099799178329 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1274.3791637347033,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1274.309113898863 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1263.9155956332493,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1264.0216274883978 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 15.991673102609107,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.93647370700153 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.012548599002312477,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012505971693353478 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 763.9154454768866,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 763.8766961210289 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 761.0069909358676,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 760.9768747999761 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 5.299249447435245,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.296943236677807 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.0069369581133774585,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006934290918384761 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3153.8202623231105,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3153.6613719093807 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3151.4502733469876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3151.3275934216717 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 6.976006877230302,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.976309865676596 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.0022119227784058184,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002212130296491788 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 708.3489941621306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 708.3078972445685 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 708.261438014179,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 708.2263259001584 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 0.26771585436914686,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.26745969784088547 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.0003779434382988207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003776037213214008 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 1819.9938483462388,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1819.8982610708185 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 1819.9914626820532,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1819.924058697637 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 0.40625995208128673,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.42302714775268396 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.00022322050838272892,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002324454925869191 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 733.1835624756561,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 733.1353563187579 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 733.1741160606168,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 733.1301766413027 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 0.24557009434086957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2517703481341914 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.0003349367155909516,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000343415913533878 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3180.698952687225,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3180.5586336401075 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3175.748944296054,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3175.6255664061678 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 13.411981866090533,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.406233981271058 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.00421667754968114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004215056386471266 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 967.2655371900835,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 967.1021903581271 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 966.2099035812704,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 966.163480716257 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 3.077643859921164,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.824353954931154 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.003181798318651724,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0029204296951134694 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 572.6792613747971,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 572.6280996726668 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 572.5139443535231,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 572.4428551554867 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 0.858739159529257,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.8594651773886974 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.0014995115371695717,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0015009133814425039 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 532.7590824961941,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 532.7274768645367 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 532.761802130893,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 532.7342732115642 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 0.12786365454708382,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.12896987757712436 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.00024000276813299984,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00024209353408275415 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 554.6373407582928,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 554.6074895734594 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 552.3072409162622,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 552.2602748815134 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 5.082858988275871,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 5.083640802689967 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.009164292799555567,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00916619572988407 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 2218.784090937828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2218.6983408967417 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 2215.829842369417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2215.7180598920554 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 6.5469513399141075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.539495551871927 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0029506932948788474,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002947446902235853 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 840.8928384305766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 840.8592126401145 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 842.4182706481768,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.3930229060037 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 2.9836070226588354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9896155209064936 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0035481417920354428,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0035554293465130176 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 5338.88169583689,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5338.658924122064 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 5315.453207715778,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5315.308199725865 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 47.52562494019412,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47.55376181003848 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.008901793980048908,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00890743583471361 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 889.321023809526,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 889.2814873353589 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 888.9929369301029,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 888.9807370820633 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 4.303815657773811,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.3043816945236575 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.004839439912640137,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004840291579015433 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 6215.286802436016,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6214.884645159016 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 6217.543731467768,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6216.925951243738 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 4.6073426192333145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.561169841015691 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0007412920377910018,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007339106196554332 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 869.5729235082665,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 869.5062731423102 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 869.5877085081014,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 869.4969461236249 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 0.8724088691324094,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8629536568889626 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0010032613085659355,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009924639804728874 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1357.849512407402,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1357.75150146027 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1357.9017639208373,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1357.8503200974787 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 0.6962382156760439,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6935381458971747 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0005127506467499825,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005107990270320233 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 3776.520843510557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3776.2301558801673 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 3776.7794384863873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3776.33801890409 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 0.674452401367297,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6869582800313143 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.00017859093840995286,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018191642237738484 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 8990.52819821564,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8989.7925566468 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 8989.59078246364,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8989.181077090965 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 4.215804918172298,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.199352469965175 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.00046891626667819276,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00046712451299672 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 13599.615103215014,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13598.584854021756 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 13600.131983050256,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13598.663997200958 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 2.396245781163654,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.4665863126730474 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.00017619952939676727,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018138551468048966 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 25740.89800691326,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25740.043296315293 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 25742.223946458194,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25741.09913951596 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 4.128683345419373,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.242336457318085 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.00016039391260982923,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00016481465895301653 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 31961.47190888384,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31960.235863325768 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 31968.170888382552,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31967.572938496014 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 81.23582746846603,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 81.71794375973674 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.002541679798103609,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002556862975266954 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 9236.31634057732,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9236.041421494181 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 9237.143378030207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9236.962586696765 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 5.544487187603614,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.471818422091439 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0006002920410213077,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005924419534712549 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 19847.195826136413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19846.44654679309 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 19841.410250602174,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19841.004785501907 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 16.93944594857672,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16.89924944467134 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0008534931633147625,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008515000105851203 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 39598.35223239493,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39596.823635130786 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 39595.176330959584,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39594.39363626092 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 9.335094574159976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.728275145513976 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.0002357445208672862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00024568322032989865 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 279.42386588522544,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 279.41168013241924 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 277.71569129225344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 277.7024211376603 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 3.726975146197914,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.723039893983644 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.013338070226717088,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0133245678642325 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 426.9831676837828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 426.966000577265 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 426.585545681407,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 426.5643061656683 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 1.3220910632783793,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.3180127212058554 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.003096354056414466,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003086926639179421 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 283.96555622855055,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 283.9540985870796 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 284.0623929321931,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 284.05205511282696 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.2536879022552802,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.254106178153615 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0008933756108473196,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008948846993863299 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 390.97191393866376,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 390.9554566619368 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 391.11018252143543,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 391.0991029024902 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.2409406995159133,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.24645291746344083 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0006162608896599985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006303861815044347 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 313.1665284509762,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 313.13931136742883 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 313.1028822568293,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 313.0673683747831 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.24566436412570813,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.25129853748740477 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.0007844528128240402,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008025135406666912 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 391.561433640327,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 391.5328257445381 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 391.6074680911991,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 391.57386980868375 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.22733934470601583,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2310908400719039 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0005805968749078615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005902208572996708 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 57.54700322746599,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57.54314999700267 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 57.536319177095535,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57.53161708568469 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.038800208785280114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.037654465159773796 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.0006742350880012737,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006543692022722976 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 70.6660755346887,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 70.66085991118476 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 70.67823838823153,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 70.6717534647515 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.08642244571597876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0866092961365417 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.0012229693677209446,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001225703964619209 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3355.2868940995213,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3355.021478169637 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3354.585205844488,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3354.25384206221 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 1.855951577648978,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.8832804423261489 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.0005531424394476618,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005613318587020164 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3354.610949730569,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3354.300245840379 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3354.5929866655706,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3354.2619773434103 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 0.5539794877059467,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.49516632782169295 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.00016513971247558243,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001476213491728243 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 5354.727666210516,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5354.4992638345775 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 5351.687997370223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5351.441454595474 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 6.553066661249372,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.566386217644469 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.0012237908386267021,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012263305855685204 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 214.32229793296727,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 214.3151233925167 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 214.47749522869464,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 214.47598298744487 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.2966268118741762,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.295077335091085 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.0013840221700448126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013768386029886135 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 225.75048026205522,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 225.7404457641773 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 225.72931287964155,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 225.72432841980282 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.047726999520087396,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.04956701391510573 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.00021141483050084783,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00021957524601899013 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 214.466166556911,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 214.45853797232593 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 213.9731989720164,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 213.96394397596228 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 1.1484647452619157,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1493624769749224 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.005354992648489186,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005359369171505021 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.018328834005764,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.0182570455331375 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.018170968299729,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.01811293083571 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.001701570423609599,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.001656741734051737 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.0008430590669571436,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0008208774683673139 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 1.5433722859030836,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.543307941409692 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 1.5428819427313056,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.5428511233479998 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.0015088970419282351,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0015076992411710128 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.0009776623927423478,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.000976927028441159 ms\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_mean",
            "value": 10370.624053108802,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10370.239926501028 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_median",
            "value": 10367.890448106107,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10367.710138699676 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_stddev",
            "value": 6.184691894695252,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.149784744492896 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_cv",
            "value": 0.0005963664156585898,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005930224168466143 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_mean",
            "value": 43237.86641556035,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 43236.339351652525 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_median",
            "value": 43225.00098796027,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 43224.47267675239 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_stddev",
            "value": 30.642384607810396,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 30.534890678909722 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_cv",
            "value": 0.0007086932623665002,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007062320986650008 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_mean",
            "value": 7616.959729117645,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7616.697304241742 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_median",
            "value": 7618.048689138772,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7617.781726330536 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_stddev",
            "value": 8.050965069191838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.085155152245449 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_cv",
            "value": 0.0010569788151058622,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010615040652518543 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_mean",
            "value": 41487.56744103342,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 41485.97091383214 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_median",
            "value": 41489.40541661722,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 41488.061929596195 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_stddev",
            "value": 29.832367694992563,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29.67556093504054 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_cv",
            "value": 0.0007190676517102026,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007153155700918209 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_mean",
            "value": 5786.780359784093,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5786.520478940999 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_median",
            "value": 5786.566399761859,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5786.343497194708 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_stddev",
            "value": 3.0762408804322905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.184043819990375 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_cv",
            "value": 0.0005315980025457656,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005502518882596425 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_mean",
            "value": 39075.464356656565,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39074.16938957698 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_median",
            "value": 39082.266488114896,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39081.2202879135 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_stddev",
            "value": 21.824279550608935,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21.96396541564264 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_cv",
            "value": 0.0005585161919359542,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005621095920595952 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_mean",
            "value": 6815.3530976985985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6815.1300497697375 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_median",
            "value": 6815.742580814952,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6815.373671754038 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_stddev",
            "value": 1.7022362582204138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.7611219054489744 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_cv",
            "value": 0.00024976494010196234,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002584135434816064 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_mean",
            "value": 39858.48208572955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39855.71602436338 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_median",
            "value": 39868.187282974264,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39865.81283087588 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_stddev",
            "value": 17.515296355438497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17.590803599070703 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_cv",
            "value": 0.0004394371144833301,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004413621270363737 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_mean",
            "value": 5501.757872659187,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5501.320758525558 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_median",
            "value": 5497.360851566942,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5496.8590419871425 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_stddev",
            "value": 9.645675505516854,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.657692494124962 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_cv",
            "value": 0.00175319883731175,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0017555225223248715 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_mean",
            "value": 38042.8798852752,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 38040.142345364504 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_median",
            "value": 37906.61053087298,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37902.34893663086 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_stddev",
            "value": 366.0094086459972,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 366.82372104694576 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_cv",
            "value": 0.009620970067191578,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009643069095708738 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_mean",
            "value": 9259.904578421887,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9259.144966122625 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_median",
            "value": 9250.783860830961,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9250.204683170241 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_stddev",
            "value": 19.59679865761281,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.49306908899185 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_cv",
            "value": 0.002116306760145101,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002105277448437531 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_mean",
            "value": 39720.69287298834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39717.76780615464 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_median",
            "value": 39720.128775383535,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39716.92969683184 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_stddev",
            "value": 23.410592244447024,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22.375128942382325 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_cv",
            "value": 0.0005893802587811142,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000563353133327777 ns\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_mean",
            "value": 128.888531880001,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 128.87873960000093 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_median",
            "value": 128.85681279999517,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 128.84302740000066 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_stddev",
            "value": 0.20865137893413488,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.21133238654245373 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_cv",
            "value": 0.0016188513895743293,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0016397769500102418 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_mean",
            "value": 127.70674792000136,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 127.69547551999949 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_median",
            "value": 127.68569240000716,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 127.67527019999534 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_stddev",
            "value": 0.08240615358428842,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0807620914235849 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_cv",
            "value": 0.0006452764237322029,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006324585197299026 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_mean",
            "value": 127.12072563333172,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 127.109555266667 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_median",
            "value": 127.0551855000027,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 127.04511666666937 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_stddev",
            "value": 0.153289371346059,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.15164682736014828 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_cv",
            "value": 0.0012058566420412704,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.001193040342576951 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_mean",
            "value": 196.26622750000138,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 196.24872019999773 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_median",
            "value": 196.24887725001372,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 196.2253700000005 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_stddev",
            "value": 0.09104831028342096,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.08996147594351636 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_cv",
            "value": 0.0004639020754776586,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00045840541457715657 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_mean",
            "value": 177.90272789999906,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 177.88743475000075 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_median",
            "value": 177.8585469999996,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 177.83869325000268 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_stddev",
            "value": 0.18095779042439222,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.18117681328092378 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_cv",
            "value": 0.0010171726569932666,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0010184913483942575 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_mean",
            "value": 165.29168475000233,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 165.2802559500003 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_median",
            "value": 165.272272750002,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 165.25823199999934 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_stddev",
            "value": 0.05425872723021815,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.05355524109538538 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_cv",
            "value": 0.0003282604766977995,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00032402685237604317 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_mean",
            "value": 163.66996975000063,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 163.6570954000007 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_median",
            "value": 163.61458650000316,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 163.59216450000247 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_stddev",
            "value": 0.1488078936306787,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.14933450597385092 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_cv",
            "value": 0.0009091948502097044,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009124841523604988 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_mean",
            "value": 25.219719835713967,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 25.217617035714568 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_median",
            "value": 25.21517678571326,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 25.21227053571502 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_stddev",
            "value": 0.009220864024653903,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.009194935419019685 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_cv",
            "value": 0.0003656211918578144,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0003646234854783191 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_mean",
            "value": 56.64029660000078,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 56.63618875000036 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_median",
            "value": 56.64044158333563,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 56.6357213333338 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_stddev",
            "value": 0.03482552036971111,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.034425364649318925 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_cv",
            "value": 0.0006148541314261166,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006078333554766026 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_mean",
            "value": 58.63223888333285,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 58.62735434999992 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_median",
            "value": 58.63646299999914,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 58.63148558333364 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_stddev",
            "value": 0.01384561059371527,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.012318788732417627 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_cv",
            "value": 0.0002361433037081431,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.000210120154132755 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_mean",
            "value": 121.40381343333316,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 121.39503730000078 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_median",
            "value": 121.42844883333245,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 121.41536850000043 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_stddev",
            "value": 0.10698147610903516,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.10392141401212193 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_cv",
            "value": 0.000881203588944776,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.000856059821912681 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_mean",
            "value": 91.05922230000091,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 91.05470730000107 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_median",
            "value": 91.07101062500078,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 91.06750150000309 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_stddev",
            "value": 0.032511567623017365,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.033374393811392074 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_cv",
            "value": 0.0003570376157607163,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0003665312294226844 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_mean",
            "value": 89.0173533250021,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 89.01386217500047 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_median",
            "value": 89.01595649999905,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 89.01340150000081 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_stddev",
            "value": 0.018584489646363826,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.018039223393219693 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_cv",
            "value": 0.00020877378344997415,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00020265633860212402 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_mean",
            "value": 140.25774391999678,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 140.25186444000158 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_median",
            "value": 140.2560182000002,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 140.24648560000514 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_stddev",
            "value": 0.09351649301023011,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.09379082187346839 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_cv",
            "value": 0.0006667474493499059,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006687313730049644 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_mean",
            "value": 141.44184664000025,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 141.433926159998 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_median",
            "value": 141.43358840000246,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 141.4282693999894 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_stddev",
            "value": 0.1439033242734093,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.1463872530803528 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_cv",
            "value": 0.0010174027537951623,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.001035022197678026 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_mean",
            "value": 137.50172819999992,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 137.4950368800046 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_median",
            "value": 137.5266819999979,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 137.51931520000653 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_stddev",
            "value": 0.07249508693759117,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0723892474885405 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_cv",
            "value": 0.0005272303692950328,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.000526486258203752 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_mean",
            "value": 211.42636693333924,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 211.41822253333663 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_median",
            "value": 211.36820299998743,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 211.35906599999998 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_stddev",
            "value": 0.19740266777116058,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.19493370705423546 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_cv",
            "value": 0.0009336710015615025,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009220288805686944 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_mean",
            "value": 170.57922699999895,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 170.56824615000042 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_median",
            "value": 170.56287050000662,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 170.55300200000545 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_stddev",
            "value": 0.2643744862300536,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.26509409603426587 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_cv",
            "value": 0.0015498633150099529,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0015541819888394582 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_mean",
            "value": 157.1498524499987,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 157.1420227499971 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_median",
            "value": 156.95348875000548,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 156.94574100000125 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_stddev",
            "value": 0.9458668168792919,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.9444310395933038 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_cv",
            "value": 0.006018884536848319,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.006010047618489888 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_mean",
            "value": 154.90157612000078,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 154.8931243600032 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_median",
            "value": 154.01435640000045,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 154.00273120000065 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_stddev",
            "value": 1.8066307758884919,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.806362547647255 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_cv",
            "value": 0.011663088401947002,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.011661993100797038 ms\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_mean",
            "value": 6615.935993710666,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6614.5509841437015 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_median",
            "value": 6612.333718529126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6607.378559115161 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_stddev",
            "value": 20.24009504737853,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.617984186401706 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_cv",
            "value": 0.0030592942656367077,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0031170648220607594 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_mean",
            "value": 14659.883440986381,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14658.65797332444 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_median",
            "value": 14662.75073399831,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14661.320191259598 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_stddev",
            "value": 26.133610932818648,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25.563929981617324 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_cv",
            "value": 0.0017826615769504551,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001743947503798649 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_mean",
            "value": 39413.88077182628,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39410.60720071952 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_median",
            "value": 39409.3027677747,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39405.13203195159 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_stddev",
            "value": 23.121722653272634,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23.564123686602827 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_cv",
            "value": 0.0005866390774135706,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005979132360633259 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_mean",
            "value": 99.28364585987342,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 99.27563835810487 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_median",
            "value": 99.13781755130913,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 99.13342745930916 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_stddev",
            "value": 0.28694519789366946,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.2868664901948445 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_cv",
            "value": 0.002890155729158628,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0028895960271750265 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_mean",
            "value": 151.97580146963736,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 151.96590974713487 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_median",
            "value": 151.97653382321624,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 151.9714918953918 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_stddev",
            "value": 0.12686366436570887,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.12719671960839302 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_cv",
            "value": 0.0008347622656956638,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008370082462576192 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_mean",
            "value": 7.317316440346711,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.316774696062166 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_median",
            "value": 7.31733163985312,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.316833390828175 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_stddev",
            "value": 0.0013148367557258506,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0011618689175064657 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_cv",
            "value": 0.00017968838254363515,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00015879522956088494 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_mean",
            "value": 7.311378700870134,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.310857131218702 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_median",
            "value": 7.31102269665052,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.310283347781828 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_stddev",
            "value": 0.0008150490403908264,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.000987866398742592 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_cv",
            "value": 0.00011147679168825253,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00013512319841735396 us\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_mean",
            "value": 8013.461403046979,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8012.930085730443 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_median",
            "value": 8013.647933429985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8012.923449356966 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_stddev",
            "value": 0.9802184381458782,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7833294925366789 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_cv",
            "value": 0.000122321477429612,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00009775818385482298 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_mean",
            "value": 10964.093672551575,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10963.221954161516 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_median",
            "value": 10965.497924270747,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10964.36214810501 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_stddev",
            "value": 3.1205147132232707,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.224993667529392 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_cv",
            "value": 0.00028461219015625777,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00029416477026675736 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_mean",
            "value": 2222.350160086672,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2222.1840149243662 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_median",
            "value": 2222.300181771642,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2222.0212928119463 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_stddev",
            "value": 1.5434531155806845,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5615180555378263 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_cv",
            "value": 0.0006945139174289661,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007026952066302994 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_mean",
            "value": 459.9576330920507,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 459.9211562933468 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_median",
            "value": 459.77797331682825,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 459.7603438944026 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_stddev",
            "value": 0.4180819903110603,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.41140165512332916 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_cv",
            "value": 0.0009089576087704369,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008945047417234466 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_mean",
            "value": 960.4546792676808,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 960.3919833704191 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_median",
            "value": 960.3420208472282,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 960.2891955554196 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_stddev",
            "value": 0.4646437508260862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.457579831608788 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_cv",
            "value": 0.000483774779649534,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004764511153070522 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_mean",
            "value": 273.1839964411006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 273.1618063802821 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_median",
            "value": 273.1242696431081,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 273.10199341714053 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_stddev",
            "value": 0.251407504301429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.24734289496374262 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_cv",
            "value": 0.0009202863548986601,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000905481253918069 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_mean",
            "value": 6062.494675735351,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6062.000849109599 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_median",
            "value": 6061.9298531386585,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6061.428306545617 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_stddev",
            "value": 3.0604447384511606,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.019097313716805 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_cv",
            "value": 0.0005048160703052401,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004980364386059525 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_mean",
            "value": 24116.06771371473,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24114.353427016205 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_median",
            "value": 24118.931046358786,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24116.893194186825 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_stddev",
            "value": 6.610763711034052,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.561154055201404 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_cv",
            "value": 0.00027412278774099365,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000272085008418708 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_mean",
            "value": 96321.72638239223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 96316.9461072885 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_median",
            "value": 96325.36286107256,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 96320.86396148487 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_stddev",
            "value": 8.50743653420157,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.222210609805385 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_cv",
            "value": 0.00008832313179715543,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00008536618883915376 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_mean",
            "value": 3236.9639246302067,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3236.835127235172 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_median",
            "value": 3236.911638469229,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3236.7824192699672 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_stddev",
            "value": 0.49498748173235557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.47342666021651025 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_cv",
            "value": 0.0001529172067584607,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014626221034029006 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_mean",
            "value": 12814.74542327585,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12814.256892987254 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_median",
            "value": 12815.567941892064,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12814.591891249063 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_stddev",
            "value": 1.664103248502072,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.681016482750628 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_cv",
            "value": 0.00012985847112339084,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00013118329816460785 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_mean",
            "value": 51252.43402016649,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51250.6356568747 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_median",
            "value": 51124.907131376094,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51123.08819231174 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_stddev",
            "value": 282.98723885090754,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 283.1913019150873 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_cv",
            "value": 0.00552143999130967,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005525615405261814 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_mean",
            "value": 1891.7210774833104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1891.652958973103 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_median",
            "value": 1890.3527914942085,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1890.3149115603205 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_stddev",
            "value": 2.9990766253114804,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.027692013954731 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_cv",
            "value": 0.0015853693554555954,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016005536319930128 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_mean",
            "value": 7426.131783521247,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7425.908542702906 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_median",
            "value": 7426.091652437802,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7425.830206488177 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_stddev",
            "value": 1.6367647930810474,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6480341712678144 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_cv",
            "value": 0.00022040610654298714,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002219303081623946 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_mean",
            "value": 29572.08071790461,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29571.004712838418 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_median",
            "value": 29568.616807432998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29566.955320945865 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_stddev",
            "value": 7.133369831316848,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.236839019214886 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_cv",
            "value": 0.00024121974707711058,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00024472753257764597 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_mean",
            "value": 2759.2356976987003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2759.147364976531 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_median",
            "value": 2759.110782562686,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2759.0784258066774 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_stddev",
            "value": 0.33637493940170726,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.31050029655921635 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_cv",
            "value": 0.0001219087371485719,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001125348723669413 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_mean",
            "value": 4519.114046779565,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4518.993774781499 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_median",
            "value": 4519.166085474217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4519.130761878964 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_stddev",
            "value": 0.6802086853194745,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6951872916188488 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_cv",
            "value": 0.0001505181498582025,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00015383674469710072 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_mean",
            "value": 6445.288538109831,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6445.045164615618 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_median",
            "value": 6444.922335637557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6444.687078336021 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_stddev",
            "value": 0.6910904806979992,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6652089845015662 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_cv",
            "value": 0.0001072241338167726,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00010321246283170758 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_mean",
            "value": 12436.859364397093,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12436.414506244211 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_median",
            "value": 12438.083616080465,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12437.451459329764 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_stddev",
            "value": 2.012900829776517,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.8298468997398565 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_cv",
            "value": 0.00016184960935868053,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001471362102655156 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_mean",
            "value": 24992.225457920904,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24991.260084979072 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_median",
            "value": 24991.440854071894,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24990.750562358695 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_stddev",
            "value": 1.951582519955386,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.7151364222124919 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_cv",
            "value": 0.00007808758460671063,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00006862944951076595 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_mean",
            "value": 3219.1684591472545,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3219.0399744325505 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_median",
            "value": 3219.1933745355414,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3219.1648410769744 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_stddev",
            "value": 0.27797151773581363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.26158206473059287 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_cv",
            "value": 0.00008634885724788918,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00008126089356088357 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_mean",
            "value": 6358.79045749502,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6358.587583837614 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_median",
            "value": 6358.925032262865,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6358.675809295364 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_stddev",
            "value": 0.2606703641878876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.26436656325740765 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_cv",
            "value": 0.00004099370248639645,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000041576302877289895 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_mean",
            "value": 1684.41616800754,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1684.3501635999442 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_median",
            "value": 1684.3079095773999,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1684.2954976325138 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_stddev",
            "value": 0.41070142524409564,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3814900850108107 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_cv",
            "value": 0.0002438242003636819,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002264909596918113 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_mean",
            "value": 3256.6106164909593,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3256.5130098495856 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_median",
            "value": 3253.5810297624816,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3253.5533869117544 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_stddev",
            "value": 6.409589290238178,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.365245274801482 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_cv",
            "value": 0.0019681779755249323,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019546199433410167 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_mean",
            "value": 60.967299216574624,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 60.96507611420687 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_median",
            "value": 60.970865163648725,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 60.96926279595925 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_stddev",
            "value": 0.017261758980742076,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.01807340075649653 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_cv",
            "value": 0.00028313143607400074,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0002964549855172711 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_mean",
            "value": 166.64486952177225,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 166.63801898643413 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_median",
            "value": 166.63322103259884,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 166.62993790150506 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_stddev",
            "value": 0.08368614438030776,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.07990190070372545 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_cv",
            "value": 0.0005021825431557863,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00047949382253656176 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_mean",
            "value": 448.7159248236154,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 448.701972289934 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_median",
            "value": 448.7052764592969,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 448.6921924310348 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_stddev",
            "value": 0.10599580599798639,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.10352696069093603 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_cv",
            "value": 0.00023622029024187636,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00023072544157225336 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_mean",
            "value": 183.5381129522793,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 183.52477624540944 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_median",
            "value": 183.5037456738301,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 183.48675511274013 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_stddev",
            "value": 0.09411009457168262,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.09438006575620646 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_cv",
            "value": 0.0005127550515687804,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005142633473640711 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_mean",
            "value": 351.00669804511506,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 350.9786282706773 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_median",
            "value": 351.0239152882078,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 351.009662656657 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_stddev",
            "value": 0.12804735361716385,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.12209454033535012 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_cv",
            "value": 0.0003648003138695258,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00034786887434408095 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_mean",
            "value": 501.24452598425535,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 501.209169649254 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_median",
            "value": 501.2978625626215,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 501.28181603436934 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_stddev",
            "value": 0.12642497417580234,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.13589384666256502 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_cv",
            "value": 0.0002522221543019374,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0002711320041444243 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_mean",
            "value": 239.44543294520645,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 239.42691568493046 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_median",
            "value": 239.44182739726733,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 239.43433458903777 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_stddev",
            "value": 0.17512085966182592,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.1728478661014125 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_cv",
            "value": 0.0007313601997240839,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0007219232875591504 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_mean",
            "value": 874.0589163955128,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 873.9905309136369 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_median",
            "value": 874.0577096370922,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 874.0259399249201 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_stddev",
            "value": 0.09938838442471237,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.10585410207765397 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_cv",
            "value": 0.00011370902185241135,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00012111584546230502 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_mean",
            "value": 1887.4477164420307,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1887.31001132079 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_median",
            "value": 1887.353776280303,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1887.1465202156628 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_stddev",
            "value": 0.802862394909903,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.8087085767130503 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_cv",
            "value": 0.0004253693429046894,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0004284980060838518 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_mean",
            "value": 2347.260210738251,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2347.070613422836 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_median",
            "value": 2347.2402852349896,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2347.04036912753 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_stddev",
            "value": 0.8021560301167495,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.8248180930141153 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_cv",
            "value": 0.00034174141684294076,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0003514244898713324 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_mean",
            "value": 30.64474479999717,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 30.643763699993087 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_median",
            "value": 30.644878999993352,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 30.644893499982118 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_stddev",
            "value": 0.015048142244395532,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.015420403213052877 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_cv",
            "value": 0.0004910513154084716,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0005032150542609867 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_mean",
            "value": 32.31918860000178,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 32.31327179999539 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_median",
            "value": 32.31503349999798,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 32.3000759999843 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_stddev",
            "value": 0.026560808526365644,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.02850508578220907 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_cv",
            "value": 0.0008218278266541684,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0008821479285243142 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_mean",
            "value": 30.750466900002493,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 30.74893129999623 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_median",
            "value": 30.753304999990405,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 30.749729500001877 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_stddev",
            "value": 0.017602964097326985,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.017773515752475755 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_cv",
            "value": 0.0005724454251237909,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0005780206010762376 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_mean",
            "value": 18.256012600005533,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 18.25490749999972 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_median",
            "value": 18.252775999997084,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 18.25276200000303 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_stddev",
            "value": 0.018390016212617426,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.016361373825398623 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_cv",
            "value": 0.0010073402454056069,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0008962726228768277 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_mean",
            "value": 19.941738200003556,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.93929469999216 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_median",
            "value": 19.94282500001532,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.937763000001496 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_stddev",
            "value": 0.012855815951484283,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.01323058392734217 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_cv",
            "value": 0.0006446687757380143,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006635432258969207 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_mean",
            "value": 18.354024500007426,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 18.353934000015215 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_median",
            "value": 18.326961000013853,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 18.326882500019792 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_stddev",
            "value": 0.0658006330111758,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.06567670965596321 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_cv",
            "value": 0.003585079283900333,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00357834509244224 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_mean",
            "value": 2212.7206861488635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2212.5643987067706 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_median",
            "value": 2211.874905951981,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2211.6549989453906 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_stddev",
            "value": 10.631867793463805,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.593168835128647 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_cv",
            "value": 0.0048048847104909895,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0047877335644197685 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_mean",
            "value": 2214.3709632912037,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2214.201381012677 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_median",
            "value": 2211.5471677216265,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2211.345212025421 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_stddev",
            "value": 8.067428682180168,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.979873942434128 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_cv",
            "value": 0.0036432146265996954,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0036039512985871626 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_mean",
            "value": 6413.538627497718,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6413.013567517102 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_median",
            "value": 6413.50987161403,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6412.860542847178 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_stddev",
            "value": 0.8153230355794342,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9170933272342706 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_cv",
            "value": 0.0001271253021044854,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014300505021219497 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_mean",
            "value": 4850.741943055445,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 4850.332373611209 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_median",
            "value": 4850.014645833135,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 4849.520138888705 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_stddev",
            "value": 1.7501165934004501,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.6674501615895245 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_cv",
            "value": 0.00036079358868100605,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00034378059752388906 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_mean",
            "value": 50.97307480000207,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 50.96823878461605 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_median",
            "value": 50.95859323077215,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 50.95072553846281 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_stddev",
            "value": 0.11112567913058632,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.11079752750339164 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_cv",
            "value": 0.002180085850551472,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0021738543482266474 ms\nthreads: 1"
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
          "id": "4bcbb3af76cb245472602c9ae96fda0bdec8c6c80f4dd5a4404efbbd11cf2a12",
          "message": "feat(engine): parameter registry, schema freeze, presets and kick voice (P1-ENG-002, P3) (#5)\n\nParameter registry with stable versioned IDs and a frozen schema, JSON preset loader and saver, macros, and the monophonic kick voice with retrigger crossfade, velocity, tempo-relative lengths and key tracking.\n\n- P1-ENG-002, P3-ENG-001 and P3-DSP-024 pass (evaluator, fresh context). P3-DSP-025, P3-PAR-001, P3-PAR-002 and P3-PRE-001 pass on merit and wait for their dependencies.\n- DSP review approved after three rounds: retrigger with up to three cores and no step from a note-on inside a fade (D-235), the 4x/8x bus clipper choice counts the bus peak (D-236), strict UTF-8 and integer macro IDs in the loader (D-237), KM_REALTIME on the realtime entry points (D-238).\n- Known and recorded: saw, square and triangle layers alias at high notes through the oversampler (BLOCKERS); the retrigger fades the new attack in (LISTENING_TODO).\n- Decisions D-060 to D-069 and D-232 to D-238.",
          "timestamp": "2026-12-18T12:20:25+01:00",
          "tree_id": "53272fcb35d29c3289a426d1220e1c3d2d40327a697939165f1c5a913575849c",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/4bcbb3af76cb245472602c9ae96fda0bdec8c6c80f4dd5a4404efbbd11cf2a12"
        },
        "date": 1797595297129,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 788.1724801643799,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 788.0357007156333 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 787.8262403294575,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.6779808490019 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.8115341536480452,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7529897496257743 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.0010296403059883452,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009555274576290985 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1547.438094462625,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1547.1619257818345 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1544.3481947170067,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1543.836615732631 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 7.95750330070824,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.962187222906193 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.0051423726281416265,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00514631797113455 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1529.857477681958,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1529.751477027175 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1528.5928211283756,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1528.503649459782 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 2.2460600421558996,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.2398326172105447 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.0014681498603119113,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001464180718794466 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 874.4142971186824,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 874.3537957201094 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 873.8967731537836,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 873.8196968920889 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 0.7880704198712883,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7993168994272922 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.0009012551858633724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000914180167501855 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3747.4989598968614,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3747.2200754220626 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3719.291950206374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3719.230360827206 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 63.48308206840073,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 63.48512562123911 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.016940119996763897,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01694192610613844 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 788.189821943711,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 788.142635908763 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 788.727097232226,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 788.6822338171637 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 1.0251589469668472,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0101565771959375 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.0013006498161049073,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001281692591127471 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2175.94515327359,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2175.8001928048734 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2172.808932249097,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2172.6354172535316 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 7.178394250754328,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.193119544793366 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.0032989775684165697,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003305965119674226 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 842.2180299312844,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.1633399304194 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 842.3738810512004,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.3010703092816 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 0.9543385781530553,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9465678810232712 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.0011331253241288588,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011239718426849091 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3673.849116128434,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3673.6284479404394 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3671.9308781928485,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3671.6556371131546 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 40.075694960744684,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 40.08810173143091 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.01090836713593103,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01091239963418338 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1198.7228116438653,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1198.5985746575338 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1193.8352208904246,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1193.7524297945217 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 12.297038859918768,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 12.284664349067834 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.010258450694748402,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.010249189852889517 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 662.2966779981223,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 662.2587605287989 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 662.0451709159685,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 662.0016364494816 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 1.1626674943560966,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.157413828845909 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.001755508570374247,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0017476761317913557 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 594.7288119148923,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 594.6911977872344 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 594.9331395744923,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 594.8971531914931 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 0.6637315032063501,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.6547922181332336 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.0011160237908590383,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0011010625692285797 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 639.9469635369326,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 639.9134477666374 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 639.3059817684646,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 639.2871185050157 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 1.1349922051228427,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.1279816792873638 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.0017735722955068605,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0017627097589902726 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3028.4151121258446,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3028.233077342186 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3005.140392980934,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3004.967659497175 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 50.35263490456746,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 50.423982321831105 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.01662672818628937,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.016651288402835602 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1256.6102759003124,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1256.5371440784988 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1257.3179059520874,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1257.224982443025 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 2.4183869718160356,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.4494400881092995 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.001924532226257147,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019493574858908246 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 6428.430205764957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6427.995624398511 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 6432.216387882812,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6431.653764722008 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 12.115288819987525,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.117186600001473 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0018846418849072435,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0018850645376933216 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1279.7946484343554,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1279.6917395056932 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1280.3540964181873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1280.2440918100956 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 2.1751167732356578,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.1909632441082607 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.0016995826446817859,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0017121023575213232 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7567.041272599074,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7566.611138498272 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7564.094391661007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7563.408230631338 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 20.704806515239518,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.685727516760316 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.002736182580398161,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0027338166502984536 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1086.753475353958,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1086.6756033281658 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1087.1461608511797,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1087.0618622498619 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 1.1025206798392762,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1032266696368043 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0010145085383602593,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010152309173574407 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1615.7415937253709,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1615.636407756906 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1615.5408682762406,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1615.4802417855924 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 0.5890903540609985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6168217456042706 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.00036459441060915506,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003817825239904347 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 4391.202569373787,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4390.989852473482 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 4381.924830822327,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4381.8537356519755 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 28.41222214361354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28.365457160559345 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.006470259956070599,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006459923186700339 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 10369.170254148403,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10368.45929335849 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 10374.835699167139,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10373.94028922885 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 8.169286242515772,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.999751389575927 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0007878437755660805,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007715467807931852 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 15399.337766834253,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15398.646866137686 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 15399.131488117075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15398.439686064297 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 6.4601268840247865,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.552745011566491 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0004195067983986976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004255403132840374 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 29005.689398209477,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29004.254965185835 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 29008.21460543818,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29006.830860411566 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 5.9520171905356305,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.798506366525912 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.00020520171435411735,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00019991916267064712 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 37034.237762237506,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37032.251790957176 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 36988.676720226016,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36986.605028559505 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 238.59624454592443,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 239.23232576973137 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.006442585536058003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00646010745228701 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 10837.550816074134,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10837.039350850104 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 10839.547156104964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10839.007573415844 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 13.376250677099453,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.34413578230873 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.001234250330550695,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012313451442124694 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 23248.791737731357,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23247.843069980205 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 23256.8996582269,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23255.65792879161 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 17.855267704996514,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.25621743415531 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0007680084155091173,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007852865050405235 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 47285.447065188106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47282.99272383004 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 47271.15938598805,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 47268.58439275081 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 42.43549348058026,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 42.62553999655195 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.0008974324261347965,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009014983515429895 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 347.50651557792116,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 347.49514773339627 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 347.09018377626296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 347.08011130384585 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.9689456915677287,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.974774454700958 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0027882806454904083,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002805145513711807 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 516.3700574857796,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 516.0639194792922 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 512.1649901191942,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 512.1232752091554 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 8.09924871588683,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.153344326262294 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.015684969719821286,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.015799097783253297 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 341.37157618058825,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 341.35121234736965 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 341.3947917138297,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 341.36652397456197 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.522860940236418,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.5265022749501427 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0015316475556823178,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0015424063425160987 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 454.4291087512015,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 454.401249607311 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 454.15612448143565,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 454.11769445766913 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.9658284259904543,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.967355879019769 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0021253665475889274,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002128858315983392 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 380.2546835108363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 380.2356135742501 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 380.0219392823244,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 380.0031486606793 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 1.129405427860752,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.133258991292379 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.0029701289079022398,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002980412541160043 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 454.23217420010667,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 454.20809709089315 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 454.00048254879755,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 453.99738230252143 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.531604708628169,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.531282782552477 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0011703369748396043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011696902498111125 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 78.04066584718183,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 78.03550206177779 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 78.04968403825808,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 78.04524772579433 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.03646122433231841,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03675679266119562 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.00046720801182957984,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00047102654163865877 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 93.15019150845535,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 93.14432136003668 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 93.1172738675039,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 93.11194928631517 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.11492260218024893,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.11474310733615811 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.00123373447031311,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012318851612288233 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3774.332167511807,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3774.0858630222137 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3773.245059629303,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3773.0774561737708 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 2.358255553896597,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.354130013332024 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.0006248139933723042,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006237616468658938 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3788.0601598099943,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3787.84411834573 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3772.987938667532,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.725704567501 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 33.98893308543948,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 34.02060541531729 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.008972648704487397,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008981522035329995 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 5031.707582120522,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5031.370568946622 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 5028.424452050835,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5028.129652533892 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 8.383164807710436,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.381750681184883 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.0016660675667041652,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016658981019837108 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 245.80880542703366,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 245.79452059025544 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 245.8287535279927,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 245.8137534911497 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.07472413931289941,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07323926093726993 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.00030399293134794007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002979694614891814 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 255.51892032548372,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.50302315871892 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 255.49552745061436,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.48799437090483 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.056293469691402774,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.05495377989607684 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.0002203103770933884,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00021508074235951195 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 256.6478223319597,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.6341765507153 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 256.6322993998396,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.6173072665091 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.04774674502485389,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.04855934434111335 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.00018603993827423225,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018921620258756608 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.5437655692307954,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5435861663003916 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.544581377289446,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5443094542125246 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.003138694336767957,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.003102851708603409 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.0012338771995082317,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0012198728510606975 ms\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/0_mean",
            "value": 47.26790659204433,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 47.26746386885805 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/0_median",
            "value": 47.18071945201379,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 47.18554692661947 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/0_stddev",
            "value": 0.19573675725962852,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.1888892175793694 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/0_cv",
            "value": 0.004141007532848366,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.003996178388234157 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/3_mean",
            "value": 92.6965167838529,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 92.69068151499378 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/3_median",
            "value": 92.67408757440207,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 92.67238418606198 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/3_stddev",
            "value": 0.20905459261214626,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.20899870669951107 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/3_cv",
            "value": 0.002255258340500688,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0022547973893762246 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/0_mean",
            "value": 46.28650248988763,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 46.2715570174869 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/0_median",
            "value": 46.294231886833856,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 46.281789313860656 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/0_stddev",
            "value": 0.07176067596040857,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.06896327409809935 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/0_cv",
            "value": 0.0015503585732382,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00149040314489605 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/3_mean",
            "value": 95.1620868606031,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 95.13953604455565 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/3_median",
            "value": 95.13818307964658,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 95.11676754629703 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/3_stddev",
            "value": 0.04993987469947969,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.04816447900423821 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/3_cv",
            "value": 0.0005247875109405014,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005062509342244623 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/0_mean",
            "value": 64.1134182149369,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 64.08608537340604 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/0_median",
            "value": 63.943935063750345,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 63.94198296903619 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/0_stddev",
            "value": 0.4144186786859495,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.3626263310072611 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/0_cv",
            "value": 0.0064638369037918475,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005658425364794415 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/3_mean",
            "value": 122.46322503575895,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 122.43840540057359 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/3_median",
            "value": 122.03019277538297,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 122.02358190272489 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/3_stddev",
            "value": 1.0843586045552687,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.0473894187126502 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/3_cv",
            "value": 0.008854565149975747,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.008554418977329668 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/0_mean",
            "value": 62.65613062902271,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 62.651343959971584 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/0_median",
            "value": 62.60387374910722,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 62.59920434238652 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/0_stddev",
            "value": 0.10868758850247488,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.10862884238411522 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/0_cv",
            "value": 0.0017346680589964505,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0017338629232521968 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/3_mean",
            "value": 123.76272253495738,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 123.75385215082326 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/3_median",
            "value": 123.76649300760505,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 123.75610585944256 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/3_stddev",
            "value": 0.02518280191080477,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.02800641185021293 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/3_cv",
            "value": 0.0002034764700953614,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00022630739458583086 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/0_mean",
            "value": 17.082116892349255,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 17.081099605455954 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/0_median",
            "value": 17.086853531414715,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 17.08572476863491 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/0_stddev",
            "value": 0.031041727278281007,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.030987183985989337 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/0_cv",
            "value": 0.0018172061152551878,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0018141211456955365 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/3_mean",
            "value": 29.8459673939001,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 29.844407746719895 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/3_median",
            "value": 29.84599160560979,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 29.84444008864341 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/3_stddev",
            "value": 0.005726806441279339,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005629260661027713 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/3_cv",
            "value": 0.00019187873409155367,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0001886202838669635 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/0_mean",
            "value": 16.87446117091671,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 16.87368701683375 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/0_median",
            "value": 16.87122878886195,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 16.870796594661464 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/0_stddev",
            "value": 0.01968156989182586,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.019378744869101995 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/0_cv",
            "value": 0.0011663524951983195,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0011484594238217831 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/3_mean",
            "value": 31.120896782792425,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 31.11987201386156 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/3_median",
            "value": 31.119567454669834,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 31.118415081760098 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/3_stddev",
            "value": 0.017185923280783603,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.017233808841957996 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/3_cv",
            "value": 0.0005522309784558059,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005537879087125304 us\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 1.8955357951483163,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8954642361186331 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 1.8939875417789647,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8938749595686768 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.006509485410099776,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.006519170653883832 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.0034341136826648217,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.003439353024794191 ms\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_mean",
            "value": 12136.19452549113,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12135.689982480017 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_median",
            "value": 12134.926087182994,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12134.477892071212 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_stddev",
            "value": 11.88083236287916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.890051641299793 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_cv",
            "value": 0.0009789586297355732,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009797590131640768 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_mean",
            "value": 49988.62380136916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 49986.53671518228 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_median",
            "value": 49994.00371004235,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 49991.816138696566 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_stddev",
            "value": 54.5631721586951,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 54.5878882330083 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_cv",
            "value": 0.001091511788272128,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010920518167530592 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_mean",
            "value": 9353.271026764338,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9353.030722795032 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_median",
            "value": 9356.002150222954,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9355.803688765633 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_stddev",
            "value": 11.78374784906477,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.713174283590837 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_cv",
            "value": 0.001259853137511533,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012523399773555438 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_mean",
            "value": 49112.83194444379,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 49111.36676487116 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_median",
            "value": 49100.33901514912,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 49099.371562852015 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_stddev",
            "value": 39.367255237292554,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 38.78933402962647 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_cv",
            "value": 0.0008015676082744447,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007898239569535269 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_mean",
            "value": 6812.698349950227,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6812.420504149416 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_median",
            "value": 6814.460507647176,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6814.400472275853 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_stddev",
            "value": 7.226576849159504,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.213886055716006 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_cv",
            "value": 0.0010607510384211126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010589314108431884 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_mean",
            "value": 45401.36941939573,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45399.67089198796 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_median",
            "value": 45399.3205968224,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45398.368602009214 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_stddev",
            "value": 13.546286190437721,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.44879488118591 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_cv",
            "value": 0.000298367348026526,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002962311095422351 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_mean",
            "value": 8158.514257444031,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8158.177875817841 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_median",
            "value": 8159.810944520546,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8159.390275417287 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_stddev",
            "value": 4.406560205575178,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.436359416994903 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_cv",
            "value": 0.0005401179757153116,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005437929258866726 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_mean",
            "value": 46647.67960854802,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46645.10711670258 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_median",
            "value": 46617.64609546955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46613.39591238665 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_stddev",
            "value": 93.45398479685907,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 93.26230792048781 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_cv",
            "value": 0.002003400503113856,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00199940173118592 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_mean",
            "value": 6887.646575827207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6887.103975697326 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_median",
            "value": 6886.987406358993,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6886.765508562685 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_stddev",
            "value": 8.20945378770461,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.156160342834557 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_cv",
            "value": 0.0011919098486435702,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011842656030191176 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_mean",
            "value": 44994.65783147909,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 44990.98373931476 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_median",
            "value": 44992.02056687338,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 44988.99524391027 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_stddev",
            "value": 7.1311532903998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.446829720916176 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_cv",
            "value": 0.0001584888881055278,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014329159278379374 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_mean",
            "value": 10886.472542594276,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10885.757541118373 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_median",
            "value": 10890.290415766991,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10889.470467640844 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_stddev",
            "value": 23.772766369824087,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23.87810899210293 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_cv",
            "value": 0.00218369782101696,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0021935183566149648 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_mean",
            "value": 48129.36349020976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48126.189048437154 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_median",
            "value": 48123.4755067018,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48122.97210580531 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_stddev",
            "value": 30.734214226367236,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 30.20504562271834 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_cv",
            "value": 0.0006385751233260968,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006276218046751661 ns\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_mean",
            "value": 152.68590991999648,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 152.67450668000038 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_median",
            "value": 152.68531219999204,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 152.67109899999696 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_stddev",
            "value": 0.09420840995008099,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.09254421878169318 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_cv",
            "value": 0.0006170078823870769,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006061537108854862 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_mean",
            "value": 151.89088419998828,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 151.8791932399995 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_median",
            "value": 151.89383319998342,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 151.87933539999676 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_stddev",
            "value": 0.11146255647737588,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.10903667384439034 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_cv",
            "value": 0.0007338330872484611,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007179171255676253 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_mean",
            "value": 151.45326947999368,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 151.44214920000198 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_median",
            "value": 151.45540239998354,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 151.44338980001066 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_stddev",
            "value": 0.0637649342585225,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.06661963561183024 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_cv",
            "value": 0.00042102051990990905,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00043990154632478877 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_mean",
            "value": 239.65413319999703,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 239.63677626666146 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_median",
            "value": 239.4680669999995,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 239.46318766665325 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_stddev",
            "value": 0.3548546425083432,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.35436834010271984 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_cv",
            "value": 0.0014806948570847667,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0014787727727917192 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_mean",
            "value": 214.81207920001003,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 214.7947800666695 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_median",
            "value": 214.8931399999962,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 214.88248700001122 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_stddev",
            "value": 0.20226865232961888,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.20272220042459344 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_cv",
            "value": 0.0009416074416433907,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.000943794818298988 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_mean",
            "value": 197.05565099999944,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 197.04210874999717 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_median",
            "value": 196.9978290000256,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 196.98355549999746 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_stddev",
            "value": 0.19209265283866786,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.18975829401171845 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_cv",
            "value": 0.0009748142307203785,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009630342225604159 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_mean",
            "value": 195.03097049998817,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 195.01536639999983 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_median",
            "value": 195.08634474999553,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 195.07309524999528 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_stddev",
            "value": 0.1547225212803253,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.15397682262267667 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_cv",
            "value": 0.0007933228291059274,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007895625122527616 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_mean",
            "value": 29.858371878260744,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 29.85616682608699 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_median",
            "value": 29.67839521739318,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 29.676086956523864 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_stddev",
            "value": 0.32429629384855896,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.32404647229594774 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_cv",
            "value": 0.010861151276793907,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.010853585933637345 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_mean",
            "value": 67.38490830000048,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 67.37999766000145 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_median",
            "value": 67.41965080000227,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 67.41464880000194 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_stddev",
            "value": 0.13997824144730495,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.1389569231385761 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_cv",
            "value": 0.002077293640055365,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0020622874438160545 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_mean",
            "value": 70.78833102000317,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 70.78310109999961 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_median",
            "value": 70.82708340000181,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 70.82503499999575 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_stddev",
            "value": 0.13709692590139205,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.13777347030804118 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_cv",
            "value": 0.001936716460551268,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0019464175511807568 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_mean",
            "value": 145.82578584000657,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 145.81530200000316 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_median",
            "value": 145.81796279999253,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 145.80840060000355 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_stddev",
            "value": 0.09279566352071042,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.09152078795370963 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_cv",
            "value": 0.0006363460548912906,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0006276487220367835 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_mean",
            "value": 107.65176051428561,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 107.64529700000074 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_median",
            "value": 107.59122614285843,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 107.58881242857603 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_stddev",
            "value": 0.37366729756866746,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.3738730041397207 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_cv",
            "value": 0.00347107465575615,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0034731940415354897 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_mean",
            "value": 104.69607122856489,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 104.69177020000222 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_median",
            "value": 104.71767057141994,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 104.71502385714919 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_stddev",
            "value": 0.17111047060683596,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.17057476118894688 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_cv",
            "value": 0.0016343542656274076,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0016293043938705248 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_mean",
            "value": 170.53062044999479,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 170.52501409999934 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_median",
            "value": 170.84608925000566,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 170.84036925000134 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_stddev",
            "value": 0.5482456897929903,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.546095587344932 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_cv",
            "value": 0.003214939864443606,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0032024368402907176 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_mean",
            "value": 172.19105800000423,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 172.18361910000226 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_median",
            "value": 172.3944025000037,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 172.38611874999776 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_stddev",
            "value": 0.3922645966178047,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.3901595325564498 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_cv",
            "value": 0.002278077625946146,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0022659503534412854 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_mean",
            "value": 166.7943871499972,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 166.7870916000027 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_median",
            "value": 167.13027299999794,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 167.12163200000418 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_stddev",
            "value": 0.5079178266270835,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.5083481583482388 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_cv",
            "value": 0.0030451733736718374,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0030478867007728947 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_mean",
            "value": 261.77451266665537,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 261.7640214666608 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_median",
            "value": 261.86568066664984,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 261.8582659999902 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_stddev",
            "value": 0.3231780395045939,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.32076980117078924 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_cv",
            "value": 0.0012345664832394514,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0012254159275729328 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_mean",
            "value": 205.13920006667382,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 205.1302782666653 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_median",
            "value": 205.21978600000543,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 205.21075166666 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_stddev",
            "value": 0.40260182173028125,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.4051926497985024 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_cv",
            "value": 0.0019625786860796414,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.001975294204358071 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_mean",
            "value": 185.79930404999345,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 185.79210780000042 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_median",
            "value": 185.8239322500026,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 185.81842000000393 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_stddev",
            "value": 0.21345910387045214,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.2128706495241599 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_cv",
            "value": 0.0011488692326480198,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.001145746458473407 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_mean",
            "value": 183.27188230000502,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 183.26551080000118 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_median",
            "value": 183.11623099998542,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 183.1049685000039 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_stddev",
            "value": 0.5035790235054268,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.5042201711960785 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_cv",
            "value": 0.0027477156734883003,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0027513096653867257 ms\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_mean",
            "value": 7774.523706527632,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7774.283509130926 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_median",
            "value": 7776.368674350985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7776.166698158531 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_stddev",
            "value": 8.215493931732288,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.215374381044345 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_cv",
            "value": 0.0010567199023181846,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001056737173450821 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_mean",
            "value": 17045.465377025317,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17044.881632354816 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_median",
            "value": 17060.550347179826,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17059.919746620006 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_stddev",
            "value": 24.182120332999457,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24.38873570147353 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_cv",
            "value": 0.0014186834913638238,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014308539201104522 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_mean",
            "value": 46573.01683300195,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46571.128050564934 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_median",
            "value": 46572.99640718508,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46570.998270123164 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_stddev",
            "value": 63.7766536045422,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 63.70841581750409 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_cv",
            "value": 0.0013693906459447916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013679809462277188 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_mean",
            "value": 132.37981232514412,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 132.3702818903595 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_median",
            "value": 132.35385198488714,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 132.34485274101823 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_stddev",
            "value": 0.20461418526963215,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.20424861970651648 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_cv",
            "value": 0.001545660034379486,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0015430096301803818 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_mean",
            "value": 175.50906663327558,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 175.4971810120235 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_median",
            "value": 175.52659218437722,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 175.51359969939847 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_stddev",
            "value": 0.07461093240662314,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.06934758610031204 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_cv",
            "value": 0.0004251115559888534,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0003951492878712449 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_mean",
            "value": 9.267587591337051,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.267011879169887 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_median",
            "value": 9.267599451974037,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.267062493381653 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_stddev",
            "value": 0.001170474633351026,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0010326343920046498 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_cv",
            "value": 0.00012629766072512076,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00011143121488014651 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_mean",
            "value": 9.266443738154322,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.26585716444232 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_median",
            "value": 9.26556855624307,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.26502774059303 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_stddev",
            "value": 0.002688422063936183,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0025016787605159946 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_cv",
            "value": 0.0002901244684480931,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00026998891911653617 us\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_mean",
            "value": 9145.976952303909,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9145.340803509736 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_median",
            "value": 9141.27592735217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9141.025173328171 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_stddev",
            "value": 6.74024411833845,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.765603880799897 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_cv",
            "value": 0.0007369627272721866,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007397869610505318 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_mean",
            "value": 12579.030308960648,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12578.25531575592 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_median",
            "value": 12575.572836822084,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12574.445374648874 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_stddev",
            "value": 10.117623364630182,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.076423845942541 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_cv",
            "value": 0.0008043245875179197,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008010986892053698 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_mean",
            "value": 2964.7874542888007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2964.616798768536 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_median",
            "value": 2965.0146871227403,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2964.831718912071 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_stddev",
            "value": 4.248747114577584,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.249913191188996 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_cv",
            "value": 0.0014330697158177169,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014335455405077495 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_mean",
            "value": 526.8006446511064,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 526.7658799457672 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_median",
            "value": 527.0504881488848,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 527.0139596732363 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_stddev",
            "value": 0.8285583808325379,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8218036084501396 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_cv",
            "value": 0.0015728120100940311,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0015600927086142097 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_mean",
            "value": 1123.089885268787,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1123.0146745118893 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_median",
            "value": 1122.5510092630786,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1122.5298102547863 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_stddev",
            "value": 1.388209989405389,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.3540156907814163 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_cv",
            "value": 0.0012360631215845661,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012056972375449413 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_mean",
            "value": 313.5892324973537,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 313.5741572239192 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_median",
            "value": 313.5864642071034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 313.58005477685276 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_stddev",
            "value": 0.25201933933508325,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.24701024409214067 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_cv",
            "value": 0.0008036606911788975,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007877251310469247 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_mean",
            "value": 6939.8211817918245,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6939.421588485547 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_median",
            "value": 6938.940344995381,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6938.589884241386 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_stddev",
            "value": 1.810651313907007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.698323069548716 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_cv",
            "value": 0.00026090748831650827,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002447355370895338 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_mean",
            "value": 27589.971460080502,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27588.40385206166 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_median",
            "value": 27587.326479969022,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27585.483595257036 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_stddev",
            "value": 10.971754844369375,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.222998661585404 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_cv",
            "value": 0.00039767184464993864,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00040680130397419557 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_mean",
            "value": 110218.6177267007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110212.93838161246 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_median",
            "value": 110223.40774557965,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110216.19175063116 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_stddev",
            "value": 32.778631838787376,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35.23423140559283 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_cv",
            "value": 0.00029739650627869086,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00031969233306886573 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_mean",
            "value": 3640.290573736209,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3640.1114986675857 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_median",
            "value": 3639.792874094341,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3639.6623001497014 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_stddev",
            "value": 1.1925313695027087,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1814734037886012 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_cv",
            "value": 0.0003275923570789997,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00032457066334947815 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_mean",
            "value": 14398.546682566759,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14397.74711433682 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_median",
            "value": 14398.976746099235,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14398.014268972896 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_stddev",
            "value": 1.722977677401682,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4228766322935544 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_cv",
            "value": 0.00011966330459502562,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0000988263386621577 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_mean",
            "value": 57420.68915326601,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57417.98785690808 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_median",
            "value": 57421.2515589181,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57417.519691498404 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_stddev",
            "value": 13.457189329518277,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.203239414520231 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_cv",
            "value": 0.00023436133435456773,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00022994953162455204 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_mean",
            "value": 2342.8218473276775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2342.7202938322507 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_median",
            "value": 2343.0349017772764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2342.8427696529934 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_stddev",
            "value": 0.5921047559705064,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.5798566829417295 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_cv",
            "value": 0.0002527314471844653,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00024751426129202686 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_mean",
            "value": 9191.486400209975,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9191.079351578222 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_median",
            "value": 9191.937651769318,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9191.465708472815 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_stddev",
            "value": 1.1492842866245103,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0334707645456622 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_cv",
            "value": 0.00012503791406341585,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00011244280731492134 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_mean",
            "value": 36601.34193143859,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36599.384709449805 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_median",
            "value": 36596.25757734113,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36594.27806229501 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_stddev",
            "value": 15.52110300041374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.06185207653019 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_cv",
            "value": 0.0004240583044601963,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004115329313894527 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_mean",
            "value": 3158.699312235912,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3158.4581338816465 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_median",
            "value": 3158.4935756066934,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3158.1156977085748 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_stddev",
            "value": 0.986391919098059,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9673667564226376 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_cv",
            "value": 0.0003122778782003891,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003062781634004989 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_mean",
            "value": 5103.085735040796,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5102.756806311312 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_median",
            "value": 5090.3306576388595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5089.878329786252 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_stddev",
            "value": 26.423527636525392,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.414825114555878 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_cv",
            "value": 0.005177950951340258,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005176579272185748 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_mean",
            "value": 7175.244576892001,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7174.840334430226 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_median",
            "value": 7166.087881045407,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7165.656826224661 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_stddev",
            "value": 22.391840162269737,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22.42976060090151 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_cv",
            "value": 0.003120707583178843,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0031261686052115783 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_mean",
            "value": 14169.593455842522,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14168.823388779656 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_median",
            "value": 14167.615556049652,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14167.296776546635 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_stddev",
            "value": 6.393038310858239,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.061100264704313 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_cv",
            "value": 0.00045118008013294187,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00042777724715688963 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_mean",
            "value": 28153.298435553326,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28151.97371405668 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_median",
            "value": 28153.306857028023,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28151.462899658538 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_stddev",
            "value": 6.076893676497379,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.266540881039215 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_cv",
            "value": 0.00021585014950941547,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00022259685749529673 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_mean",
            "value": 3783.1410378328374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3782.976431558677 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_median",
            "value": 3782.790239791094,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3782.703476372274 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_stddev",
            "value": 0.5412038867904995,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4884354226372828 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_cv",
            "value": 0.00014305675664170501,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00012911405383406942 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_mean",
            "value": 7280.050719454576,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7279.718633036474 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_median",
            "value": 7279.54255385517,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7278.973332362989 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_stddev",
            "value": 1.6050622148857614,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6751000908671798 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_cv",
            "value": 0.000220474042934417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00023010505972927584 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_mean",
            "value": 2053.249284094648,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2053.13621533785 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_median",
            "value": 2053.1326617715126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2053.047512885284 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_stddev",
            "value": 0.353163732848472,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3402074542650439 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_cv",
            "value": 0.0001720023650241742,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00016570135567408597 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_mean",
            "value": 3803.223646166282,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3803.0348909757536 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_median",
            "value": 3802.7882780064974,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3802.669514554328 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_stddev",
            "value": 0.7543394539967857,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7100316171510748 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_cv",
            "value": 0.00019834212346601642,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018670131552984523 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_mean",
            "value": 73.42540268147133,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.42123655598765 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_median",
            "value": 73.33989305541371,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.33214266262007 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_stddev",
            "value": 0.23366385299140124,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.23429528754658668 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_cv",
            "value": 0.0031823298811865506,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0031911106178104734 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_mean",
            "value": 200.7204697047925,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 200.707520492975 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_median",
            "value": 200.76318142735295,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 200.74469418169514 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_stddev",
            "value": 0.10479592978298355,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.10465248596596935 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_cv",
            "value": 0.0005220988668326208,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.000521417860720532 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_mean",
            "value": 546.2262162119995,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 546.1922107560782 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_median",
            "value": 546.2776212003562,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 546.238295401486 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_stddev",
            "value": 0.09992392328930627,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.09749003301982288 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_cv",
            "value": 0.00018293505570322926,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0001784903392980838 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_mean",
            "value": 221.4012846886895,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 221.38562045742498 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_median",
            "value": 221.4192833545228,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 221.40894186784067 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_stddev",
            "value": 0.07090869999618389,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.07078501876237259 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_cv",
            "value": 0.0003202723059890462,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0003197362982117683 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_mean",
            "value": 425.5271529483339,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 425.49698516715944 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_median",
            "value": 425.4597045592799,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 425.43603161091505 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_stddev",
            "value": 0.16330462464238293,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.16958474554091835 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_cv",
            "value": 0.00038377016251701067,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0003985568675047035 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_mean",
            "value": 611.4398228820634,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 611.4042158951554 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_median",
            "value": 611.386179039331,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 611.3480890828976 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_stddev",
            "value": 0.11351763981655993,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.11998047646191438 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_cv",
            "value": 0.0001856562748587208,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00019623756811400336 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_mean",
            "value": 290.56458365142765,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 290.5472137759392 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_median",
            "value": 290.52202614103965,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 290.5007817427298 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_stddev",
            "value": 0.1175130753061177,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.12130454213145178 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_cv",
            "value": 0.00040443014020969206,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0004175037184317934 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_mean",
            "value": 1065.561064535762,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1065.452623439844 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_median",
            "value": 1065.5033257229663,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1065.400954337967 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_stddev",
            "value": 0.6003421297910038,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.5660707914811297 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_cv",
            "value": 0.0005634047167935493,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005312960698839466 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_mean",
            "value": 2281.031790228017,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2280.5823811075493 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_median",
            "value": 2279.651638436384,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2279.5265798046107 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_stddev",
            "value": 4.4766236839568,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.81472044109577 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_cv",
            "value": 0.001962543311818248,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0016726957432878073 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_mean",
            "value": 2828.9231606558333,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2827.666849180436 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_median",
            "value": 2820.8133319674844,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2820.720860655944 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_stddev",
            "value": 18.361077461456514,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 15.94778549041967 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_cv",
            "value": 0.006490482921847847,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005639909629043442 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_mean",
            "value": 34.24877700000479,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.24615830001585 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_median",
            "value": 34.20486999999639,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.204790000046614 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_stddev",
            "value": 0.0703219855550836,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.06850528290776332 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_cv",
            "value": 0.0020532699767665786,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.002000378620796471 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_mean",
            "value": 36.494079500016596,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.49265289998311 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_median",
            "value": 36.48070750000443,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.480636999954186 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_stddev",
            "value": 0.05413905020307234,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.054801513849241645 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_cv",
            "value": 0.0014835022815974225,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0015017136188875708 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_mean",
            "value": 34.487735899983825,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.48765619999677 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_median",
            "value": 34.46313699998882,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.46295700001656 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_stddev",
            "value": 0.07279403619638719,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.07283763234065023 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_cv",
            "value": 0.0021107223857052713,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.002111991372166864 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_mean",
            "value": 20.267288399998055,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.266187299978355 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_median",
            "value": 20.263885500014567,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.261399999981222 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_stddev",
            "value": 0.019045435207439523,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.017997288053782635 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_cv",
            "value": 0.0009397130406177746,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0008880450864974417 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_mean",
            "value": 22.51178669999945,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 22.509875900004776 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_median",
            "value": 22.49889649999659,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 22.498815500000546 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_stddev",
            "value": 0.03202205051585311,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.032786277043086474 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_cv",
            "value": 0.0014224570862628994,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0014565285561205393 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_mean",
            "value": 20.51001900000529,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.509924999987565 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_median",
            "value": 20.505930000012995,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.505861499998446 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_stddev",
            "value": 0.010923320819814432,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.01095277614925103 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_cv",
            "value": 0.0005325846270455242,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0005340232179911761 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_mean",
            "value": 3235.0429424872295,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3234.8455457632126 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_median",
            "value": 3236.337796971833,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3236.1302516348323 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_stddev",
            "value": 4.612932956853262,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.629228461714574 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_cv",
            "value": 0.0014259263443676747,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014310508480930818 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_mean",
            "value": 3232.983461714907,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3232.7950851678133 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_median",
            "value": 3233.654658609679,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3233.5602064621235 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_stddev",
            "value": 1.9408994142626803,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.9863625274395305 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_cv",
            "value": 0.0006003431311192504,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006144412111219287 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_mean",
            "value": 8090.539611298595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8089.956717884501 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_median",
            "value": 8088.876498676791,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8088.294567189807 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_stddev",
            "value": 4.170477190148872,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.152505412014029 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_cv",
            "value": 0.0005154757767114469,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005132914250127034 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_mean",
            "value": 6123.742289473779,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 6123.375628070144 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_median",
            "value": 6123.588622806277,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 6123.10889473739 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_stddev",
            "value": 2.1375894801919224,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.061627301013229 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_cv",
            "value": 0.0003490658782075573,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0003366815015499835 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_mean",
            "value": 57.53956903636416,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 57.53622763636694 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_median",
            "value": 57.59569645455154,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 57.59413309091211 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_stddev",
            "value": 0.14721046474388366,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.14783976184998415 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_cv",
            "value": 0.0025584213995563437,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0025695073855787356 ms\nthreads: 1"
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
          "id": "e7a48e74eb3a49cf298b33a68503bd7e69adcb69b47895f93851d232563645a3",
          "message": "feat(dsp): FDN and plate reverbs, distortion in the loop and gated reverb (P3-DSP-014 to 017) (#8)\n\nFDN reverb, Dattorro plate, a distorted FDN with the shaper inside the feedback loop, and a gated reverb, plus a Reverb wrapper that switches between FDN and plate with a click-free crossfade.\n\n- P3-DSP-014, P3-DSP-015, P3-DSP-016 and P3-DSP-017 pass (evaluator, fresh context). The P3-DSP-027 reverb part passes on merit and waits for P3-DSP-026.\n- DSP review closed after three rounds. The plate's minimum decay is 0.55 s, so its RT60 stays within 10% for every modulation depth, rate and LFO phase (D-073).\n- Decisions D-070 to D-087, D-230 and D-231.",
          "timestamp": "2026-12-18T13:41:44+01:00",
          "tree_id": "f1197be4ad88e02bd916cc5742e4e0ac3b3783cc1ad1dfe2fe478b2e5a478996",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/e7a48e74eb3a49cf298b33a68503bd7e69adcb69b47895f93851d232563645a3"
        },
        "date": 1797599881880,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 628.2698646025658,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 628.1258132768146 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 630.0666681233442,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 629.7979617551415 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 4.763697682667839,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.7624123917927985 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.00758224761533212,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007581940259624399 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1146.074015260006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1145.8100080573345 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1143.7930635159346,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1143.6723486640158 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 15.357816462396972,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.258931764707427 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.013400370532711883,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.013317156995842799 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1150.3575240791472,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1150.2074993492135 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1149.6397419627797,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1149.4262771703773 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 13.613017146681681,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.563703778222358 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.011833727221090507,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0117923972725762 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 685.7631191452595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 685.6761142834857 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 685.3281305316682,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 685.1987838239808 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 5.4047862745768604,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.410063922739878 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.007881418705213293,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007890115770465856 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 2575.7516252507585,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2575.28888647009 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 2576.9297218261445,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2576.842706780005 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 22.176450489977604,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22.176636203566567 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.00860970066856452,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008611319809624833 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 688.6712482821924,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 688.63411012169 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 687.1111951093471,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 687.0923609462902 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 8.074857577728462,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.077168959083636 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.011725271815645307,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011729260634005338 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 1579.0341674245424,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1578.9618861404117 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 1575.338086576983,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1575.2126977991938 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 25.258339205615826,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25.2513305698591 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.015996068816429107,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01599236231824635 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 664.2372647352709,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 664.210364625274 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 664.1567243144615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 664.1265022384462 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 2.5912839808161885,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.5909345367374064 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.0039011421345788756,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003900774023902997 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 2617.907888767966,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2617.8009050702262 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 2627.2483153602107,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2627.125361386847 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 29.05433789174051,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29.065266119225395 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.01109830411390601,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011102932260024442 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 878.0430767123304,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 877.9946866749699 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 876.2656662515699,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 876.2084445828139 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 7.100077510650877,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.095558473943891 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.00808625191515182,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.008081550585249314 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 515.6400484716111,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 515.6093161572068 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 516.2287496361046,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 516.1979636099007 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 1.384945716792531,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.3677743735805952 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.002685876942447732,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0026527340191882178 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 472.2510228152081,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 472.21683749166095 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 470.5826330887274,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 470.5685410273485 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 7.553625382185684,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.544762812265063 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.015994937050970492,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.015977326967715966 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 497.1673779193222,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 497.11923708421864 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 496.97298443030013,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 496.92900283085794 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 0.9412677969137041,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.9319286961477238 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.001893261381816665,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0018746582844265242 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 1725.5745571438983,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1725.4637254949728 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 1715.2482380731974,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1715.1837371843296 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 27.771556217117485,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.79337233771801 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.01609409231385739,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.016107769712600074 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 798.7177663857494,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 798.6653315379331 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 797.0748656004059,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 797.0251510754738 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 5.513463041749205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.519780100072154 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.006902892703511515,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006911255418390461 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 3816.6847216890637,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3816.4182078420695 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 3799.6552234714813,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3799.3433781189938 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 34.23449040631511,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 34.25529059458958 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.008969693045844438,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008975769616705258 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 796.6782476431684,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 796.6225375397919 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 789.1330266820052,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 789.0571593642587 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 15.761272529726265,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.772412529392279 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.019783736503856106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01979910407518998 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 4216.592481311443,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4216.2880549479505 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 4209.014584284844,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4208.610887435962 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 20.21894628293081,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.14505010742325 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.004795091385412307,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004777911244413763 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 777.7006611019973,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 777.6523034191143 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 773.0200407187026,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 772.985689124929 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 11.62448590679188,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.60222679933998 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.014947249614421121,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.014919555627017776 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1280.6267278308576,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1280.54797190932 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1278.058841597744,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1277.9794622108666 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 14.307041517699966,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.297833718001877 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.011171906072844053,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011165402649213955 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 3330.7843181796648,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3330.5429858685784 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 3336.788601149087,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3336.669307436735 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 37.84068955830112,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37.78584280204991 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.011360894595235083,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011345249997485225 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 8016.526085088122,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8015.872241196017 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 7992.1212200034015,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7991.5165901431565 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 116.6485511922327,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 116.57362084769552 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.014551009995366397,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.014542849154779196 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 8781.361386704619,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8780.720430899757 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 8728.828719876978,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8727.624372768865 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 113.75383867089661,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 113.66243205966694 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.012954009482302492,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012944545149129637 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 16878.894431074146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16877.596996534485 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 16886.635348478576,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16885.51768867927 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 123.88847752285324,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 123.60275997588451 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.007339845511135716,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007323480943481713 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 21813.213038214344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21811.88137708394 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 21782.971905752263,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21781.65268680364 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 75.68961437870186,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 75.60045287448783 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0034698975454052552,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0034660216405685844 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 7381.2196223065375,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7380.746283830197 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 7391.555729337146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7390.682965749646 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 16.836952783086282,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16.71541524454981 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.002281052948513263,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002264732399915993 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 16120.224748357947,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16119.450323708754 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 16065.57688672582,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16065.4416615474 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 158.29019425369717,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 158.40037103306423 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.009819354055210743,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009826660826026205 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 27811.69701655759,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27810.547758512956 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 27631.344306466694,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27630.327475788577 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 369.2248138313734,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 369.00309070480625 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.013275882216448594,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01326845820905676 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 196.48372742833365,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 196.47210089405556 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 197.42703552023,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 197.41261832856702 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 3.437472900123951,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.4354619353994322 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.017494949556969036,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.017485749476725706 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 330.3385345078464,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 330.3254689937625 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 329.67984471458004,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 329.66957889325346 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 3.527906682189397,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.523181684982583 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.010679670440039445,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0106657887922324 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 209.1793247208803,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 209.1712590965974 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 208.44085242802277,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 208.43053341743445 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 1.792754968053525,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.7924679955484604 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.008570421433598653,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00856937995826989 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 203.6141665092403,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 203.60307638541886 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 203.7203966106453,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 203.70542144293296 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 1.4450164106772958,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.445172966193827 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.007096836312770599,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007097991797816095 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 254.06937667727803,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 254.05458862475683 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 256.2321211429213,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.2248906694755 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 3.962436308201165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.959823090101022 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.015595883140353034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01558650489855844 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 203.98513649970369,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 203.97302618490215 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 203.3960026904383,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 203.38683774336369 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 2.460124141547914,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.4630888264728537 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.012060310784219748,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012075561521747763 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 50.143731900000724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 50.139603980000516 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 49.95592610000016,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 49.953051500000356 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.6418822200996486,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.640259144065694 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.01280084660191874,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012769529338944879 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 60.1098379867291,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 60.10627268283995 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 59.96044420418947,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 59.95569381562564 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.29309859195059845,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2943084328724731 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.00487605027342293,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004896467868261223 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 2904.164048467816,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2903.979236649114 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 2898.525844930421,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2898.3838734832616 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 11.630264730828197,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.659345276911829 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.004004685870608484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004014954766124804 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 2929.5149429970766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2929.3172742642096 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 2923.0218908491033,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2922.84336122078 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 46.662836937887576,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46.677430572660896 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.015928519855969256,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.015934576627376563 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 4506.44995313781,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4506.119750942179 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 4639.875235130197,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4639.468838276329 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 216.9030072490005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 216.77335420998907 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.04813168003740338,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.04810643440282833 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 186.96359526877634,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 186.95066414260742 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 186.92862224014272,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 186.92072537530848 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.6634522054941724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6672655984552013 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.003548563582875064,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003569206889504313 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 196.3599998414267,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 196.3462845063704 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 195.77818280729082,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 195.77313999661428 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 1.5050844159455674,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5034183388628644 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.0076649236970921745,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007656973711738795 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 201.79118271506334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 201.77875279215476 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 201.5480403894142,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 201.53354970866263 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.7238968595415465,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7192150433117913 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.0035873562452117427,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003564374510990409 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 1.6418600403755943,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.641610714084532 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 1.6411692394366502,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.6410551713615267 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.005218223901948172,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.005328033829870609 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.003178239176071576,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0032456134600960277 ms\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/0_mean",
            "value": 32.99685382894109,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 32.9910129347198 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/0_median",
            "value": 32.97741072270387,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 32.972678742230485 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/0_stddev",
            "value": 0.290646737201455,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.2889649903593787 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/0_cv",
            "value": 0.008808316656739337,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.008758900217194346 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/3_mean",
            "value": 56.69444827582602,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 56.69008983242056 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/3_median",
            "value": 56.617880357602395,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 56.61279705131159 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/3_stddev",
            "value": 0.3706186295669774,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.3694499750642485 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/48000/3_cv",
            "value": 0.0065371238426004,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.006517011635655642 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/0_mean",
            "value": 32.59159237898265,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 32.58092210162226 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/0_median",
            "value": 32.55523076219512,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 32.5480901790904 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/0_stddev",
            "value": 0.1533038775581252,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.14902335003915235 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/0_cv",
            "value": 0.004703786049342784,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.004573945131888463 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/3_mean",
            "value": 58.70157803936414,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 58.691317780691506 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/3_median",
            "value": 58.71924780214988,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 58.71455357449969 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/3_stddev",
            "value": 0.34605892438106306,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.3470395047630511 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerBlock64/192000/3_cv",
            "value": 0.005895223534689352,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005912961539896137 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/0_mean",
            "value": 45.16538749495798,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 45.1629177087533 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/0_median",
            "value": 45.1557310071279,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 45.15319974452037 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/0_stddev",
            "value": 0.5522682908466605,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.5515824581932456 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/0_cv",
            "value": 0.01222768853490547,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.012213171472894897 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/3_mean",
            "value": 75.04946369805077,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 75.04071721798212 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/3_median",
            "value": 75.09198123409746,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 75.08707071670882 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/3_stddev",
            "value": 0.9920090286097949,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.9884348301944618 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/48000/3_cv",
            "value": 0.013218069520136488,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.013171980050819683 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/0_mean",
            "value": 43.881561732490944,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 43.87887853789877 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/0_median",
            "value": 43.82457094573434,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 43.82069825373715 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/0_stddev",
            "value": 0.2586713875343521,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.25920347424931206 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/0_cv",
            "value": 0.005894762568188762,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005907249293653541 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/3_mean",
            "value": 75.8104443323309,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 75.80636700300492 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/3_median",
            "value": 75.78331805495733,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 75.77896908544612 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/3_stddev",
            "value": 0.15940925839085673,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.15955454177148798 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceRetriggerStorm64/192000/3_cv",
            "value": 0.0021027347853556032,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0021047643895817265 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/0_mean",
            "value": 12.073726712979411,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 12.072996449070041 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/0_median",
            "value": 11.999561839582386,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 11.998975505490048 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/0_stddev",
            "value": 0.17325625177209256,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.17312140354180075 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/0_cv",
            "value": 0.014349856998654762,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.014339555575296797 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/3_mean",
            "value": 18.45663732955824,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 18.455397866259045 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/3_median",
            "value": 18.405260566632485,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 18.40384124867368 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/3_stddev",
            "value": 0.15535055866664643,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.15553599546812952 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/48000/3_cv",
            "value": 0.008417056470945173,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.008427669595380934 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/0_mean",
            "value": 12.004905514868636,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 12.004247566168972 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/0_median",
            "value": 11.965670896207623,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 11.964870013968149 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/0_stddev",
            "value": 0.12580441235977544,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.12557353939917487 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/0_cv",
            "value": 0.010479417118607122,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.010460758886135697 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/3_mean",
            "value": 19.502808444902634,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 19.50177449272143 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/3_median",
            "value": 19.34477423664645,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 19.343891363040285 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/3_stddev",
            "value": 0.300783769842646,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.3007230406973577 us\nthreads: 1"
          },
          {
            "name": "BM_KickVoiceBlock64/192000/3_cv",
            "value": 0.01542258750540415,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.015420291153997056 us\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 1.1755443879598524,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.175462060535113 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 1.1730721036788685,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.1729844431438117 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.009841320468947125,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.009811637623314716 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.008371713199215433,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00834704747412103 ms\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_mean",
            "value": 8121.875821323278,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8121.250107473867 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_median",
            "value": 8184.838225447788,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8184.468127841121 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_stddev",
            "value": 188.03048651090361,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 187.88040059981546 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/0_cv",
            "value": 0.023151115659420195,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.023134418730302603 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_mean",
            "value": 28213.94531287833,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28212.27191764203 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_median",
            "value": 28422.461929753736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28420.869035124437 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_stddev",
            "value": 562.8113781639973,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 562.7384589388249 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Diode>/1_cv",
            "value": 0.019947985718505683,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.019946584258849664 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_mean",
            "value": 6357.42920962512,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6357.016396378142 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_median",
            "value": 6375.970703611506,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6375.42302544726 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_stddev",
            "value": 67.95870750266967,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 68.03989243024748 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/0_cv",
            "value": 0.010689652257516367,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010703117341181099 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_mean",
            "value": 29706.47729279442,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29704.778050812834 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_median",
            "value": 29679.854935444997,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29679.00620574954 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_stddev",
            "value": 278.52940153310794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 278.40007626318277 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::HalfSine>/1_cv",
            "value": 0.009376049498829933,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009372232163692758 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_mean",
            "value": 4811.561761080247,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4811.280828710628 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_median",
            "value": 4808.704768308344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4808.508082590657 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_stddev",
            "value": 59.8402071261703,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 59.846508504981685 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/0_cv",
            "value": 0.01243675340722126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012438789302810225 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_mean",
            "value": 27554.299102027824,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27552.987022063742 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_median",
            "value": 27567.82125878508,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27566.907195968233 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_stddev",
            "value": 302.92474864560415,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 302.29349453585286 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Inflator>/1_cv",
            "value": 0.010993738128628748,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010971351102288248 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_mean",
            "value": 5403.480605247842,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5403.164411004826 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_median",
            "value": 5373.840823161256,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5373.601360822872 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_stddev",
            "value": 243.4632323801568,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 243.55053010537426 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/0_cv",
            "value": 0.04505674215684353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.045075535663753975 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_mean",
            "value": 27742.369189608748,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27740.674501744485 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_median",
            "value": 27772.287049245042,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27771.428344320964 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_stddev",
            "value": 557.6009825949121,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 557.0756814968752 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Wavefolder>/1_cv",
            "value": 0.020099256079533702,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.020081547817514072 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_mean",
            "value": 4483.325012693616,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4483.069602691033 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_median",
            "value": 4439.791546077722,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4439.583898197483 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_stddev",
            "value": 72.11458637382967,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 72.12788213571767 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/0_cv",
            "value": 0.016085067705252684,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.016088949877651193 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_mean",
            "value": 26309.95717466392,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26308.58911324456 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_median",
            "value": 26217.69431861779,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26216.470172746147 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_stddev",
            "value": 310.1934077499252,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 309.8194028208436 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Bitcrusher>/1_cv",
            "value": 0.01178996247278717,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011776359480443248 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_mean",
            "value": 7209.183013801174,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7208.811832053123 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_median",
            "value": 7158.802504215385,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7158.664272778342 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_stddev",
            "value": 110.69889764892989,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110.8017248650616 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/0_cv",
            "value": 0.01535526250852687,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.015370317251505297 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_mean",
            "value": 26749.36869677594,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26747.833401764405 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_median",
            "value": 26634.19354470794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26632.120970195818 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_stddev",
            "value": 610.59080538357,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 610.2611679901813 ns\nthreads: 1"
          },
          {
            "name": "BM_P3Shaper<km::dsp::shape::Waveshaper>/1_cv",
            "value": 0.022826363205243182,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.022815349520979366 ns\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_mean",
            "value": 88.88963960000353,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 88.8843913499997 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_median",
            "value": 88.50520712500298,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 88.50211700000443 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_stddev",
            "value": 1.4163818794215546,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.4171711275575827 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/1_cv",
            "value": 0.015934161571530304,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.015943981907657938 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_mean",
            "value": 86.03018040000023,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 86.02527782500005 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_median",
            "value": 86.27668937499777,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 86.27073237499872 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_stddev",
            "value": 0.7469134229733037,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.7469863074306037 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/18/1_cv",
            "value": 0.00868199298781549,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.008683335018692841 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_mean",
            "value": 86.78262344999865,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 86.77572745000079 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_median",
            "value": 85.42835812500016,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 85.42039087500086 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_stddev",
            "value": 3.1332908637873067,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.1354154279323763 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/1_cv",
            "value": 0.0361050489052409,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.03613240153750331 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_mean",
            "value": 139.33390847999817,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 139.32451611999798 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_median",
            "value": 137.746616000004,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 137.73896059999515 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_stddev",
            "value": 3.15778365834666,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.1568630894088123 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/1_cv",
            "value": 0.02266342552789273,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.022658345977601364 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_mean",
            "value": 127.42778549999989,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 127.29753376666699 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_median",
            "value": 127.18974183332914,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 127.18081266666559 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_stddev",
            "value": 1.2644073425356166,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.1678959672664408 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/30/1_cv",
            "value": 0.009922540343727606,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00917453726485513 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_mean",
            "value": 118.80819126666707,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 118.80040663333489 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_median",
            "value": 118.48190883333132,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 118.47745966666898 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_stddev",
            "value": 1.8676087675171318,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8659253259679154 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/1_cv",
            "value": 0.01571952865880477,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.01570638837733022 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_mean",
            "value": 116.60150873333541,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 116.5947173666666 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_median",
            "value": 114.83436633333592,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 114.82577350000156 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_stddev",
            "value": 3.4264578162798736,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.4258054460279332 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/1_cv",
            "value": 0.02938605043367057,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.029382166906022623 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_mean",
            "value": 19.37044538888889,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.369011783333512 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_median",
            "value": 19.334026138887833,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.331644972222904 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_stddev",
            "value": 0.07894698023325457,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.07911159915885427 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/0/0_cv",
            "value": 0.004075640938981169,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004084441686742509 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_mean",
            "value": 43.485713612500376,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 43.482725787499284 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_median",
            "value": 43.2066243125,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 43.20399781249762 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_stddev",
            "value": 0.5519395765170558,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.550803735588733 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/12/0_cv",
            "value": 0.0126924346104877,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.012667185085877984 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_mean",
            "value": 46.302661093333576,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 46.299377146666146 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_median",
            "value": 45.94931953333419,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 45.94641026666674 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_stddev",
            "value": 1.2479967396752396,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.2486829759782245 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/24/0_cv",
            "value": 0.02695302408558371,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.02696975754171971 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_mean",
            "value": 93.04889299999815,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 93.04180034999945 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_median",
            "value": 93.4960047499942,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 93.48970312500171 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_stddev",
            "value": 0.8558848874793128,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.8572148244807121 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/25/0_cv",
            "value": 0.009198227511200264,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.009213222672563182 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_mean",
            "value": 73.63511073999916,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 73.62963264000086 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_median",
            "value": 73.83550849999665,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 73.83028940000145 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_stddev",
            "value": 1.6423695305884345,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.6422075964257128 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/36/0_cv",
            "value": 0.02230416324608427,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.02230362338564146 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_mean",
            "value": 70.83188972000244,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 70.82573583999876 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_median",
            "value": 70.49043370000163,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 70.48565040000199 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_stddev",
            "value": 0.8799201755951982,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.8798569209940827 ms\nthreads: 1"
          },
          {
            "name": "BM_ShaperChainKick2s/48/0_cv",
            "value": 0.012422655657974273,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.012422841931099072 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_mean",
            "value": 94.14711008571108,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 94.14026708571687 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_median",
            "value": 94.7996777142797,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 94.78793199999862 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_stddev",
            "value": 1.2676603980673853,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.2658833338512134 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/12_cv",
            "value": 0.013464676684322156,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.01344677865316228 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_mean",
            "value": 96.26030997142803,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 96.25335840000034 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_median",
            "value": 95.89121257142455,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 95.88387785713947 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_stddev",
            "value": 2.033017593204467,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.035239230583407 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/18_cv",
            "value": 0.021119998406486606,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.021144604867973104 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_mean",
            "value": 93.12634907500127,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 93.11904885000077 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_median",
            "value": 92.87433424999847,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 92.8620680000023 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_stddev",
            "value": 0.7418885046612552,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.7439913480460526 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/24_cv",
            "value": 0.007966472561527778,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.007989679418273467 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_mean",
            "value": 150.12432391999937,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 150.11591416000104 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_median",
            "value": 149.25562700000228,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 149.24185260000513 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_stddev",
            "value": 3.1163526182013266,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.1170191258945 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/25_cv",
            "value": 0.020758478951499012,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.02076408183193839 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_mean",
            "value": 117.69005086666769,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 117.68388049999888 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_median",
            "value": 117.2772883333361,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 117.27337816666743 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_stddev",
            "value": 0.995774540803974,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.9967307512753312 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/30_cv",
            "value": 0.00846099167662097,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.008469560546784832 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_mean",
            "value": 111.83888813333172,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 111.83207803333441 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_median",
            "value": 111.87863083332181,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 111.87498583333877 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_stddev",
            "value": 2.3264540790876116,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.3261958992388774 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/36_cv",
            "value": 0.020801834835071566,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.020800792940157076 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_mean",
            "value": 109.60116353333737,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 109.59546356666769 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_median",
            "value": 109.09031983334216,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 109.08289633333843 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_stddev",
            "value": 1.1301128130057767,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.1293595462012365 ms\nthreads: 1"
          },
          {
            "name": "BM_DiodeChainKick2s/48_cv",
            "value": 0.010311138828941632,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.010304801945695856 ms\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_mean",
            "value": 5280.501681932879,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5276.185966419498 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_median",
            "value": 5298.7746428620985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5291.658611349437 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_stddev",
            "value": 32.710276923629124,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28.94885746554825 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/0_cv",
            "value": 0.006194539627843812,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005486701501765564 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_mean",
            "value": 11609.994989337663,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11609.363642469603 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_median",
            "value": 11628.956811580447,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11628.26504122317 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_stddev",
            "value": 118.34936010353931,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 118.38982903945839 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/1_cv",
            "value": 0.010193747733072104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010197787982655861 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_mean",
            "value": 27764.310924850775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27762.484389565885 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_median",
            "value": 27842.089704800113,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27839.5715512314 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_stddev",
            "value": 360.1201513466383,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 359.92903250052325 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveStage/2_cv",
            "value": 0.01297061368896818,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012964582976435537 ns\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_mean",
            "value": 74.07685050010579,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 74.0720329857408 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_median",
            "value": 73.78921653542211,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.78564545648024 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_stddev",
            "value": 0.9744539091541009,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.9732739978898483 us\nthreads: 1"
          },
          {
            "name": "BM_DrawnCurveRebuild_cv",
            "value": 0.013154634714831852,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.013139561028076657 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_mean",
            "value": 121.71732326098379,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 121.7115625021377 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_median",
            "value": 122.23345393951267,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 122.23062143224229 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_stddev",
            "value": 1.3936245929421156,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.393143528893109 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/1_cv",
            "value": 0.011449681570419803,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.011446271005424325 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_mean",
            "value": 6.744382029505493,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 6.7440859343091875 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_median",
            "value": 6.708136734928281,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 6.707724230394673 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_stddev",
            "value": 0.10731059058311794,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.10736714033573136 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/0_cv",
            "value": 0.015911107958246264,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.015920191614036606 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_mean",
            "value": 6.638291306488098,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 6.637972826622087 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_median",
            "value": 6.630016520626773,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 6.629807265925128 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_stddev",
            "value": 0.06760795376711262,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.06744496036603914 us\nthreads: 1"
          },
          {
            "name": "BM_AutomationLane/2_cv",
            "value": 0.010184541570363796,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.010160475513781268 us\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_mean",
            "value": 5696.197693960066,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5695.928130528036 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_median",
            "value": 5738.728140005147,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5738.548742734121 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_stddev",
            "value": 130.57383495725702,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 130.56462176243377 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/0_cv",
            "value": 0.022922981605029317,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.02292244894430048 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_mean",
            "value": 7521.52526174165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7521.227996861356 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_median",
            "value": 7537.260609796594,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7537.082995179953 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_stddev",
            "value": 76.49076733525361,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 76.52641168295875 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/1_cv",
            "value": 0.010169581923007699,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01017472302593321 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_mean",
            "value": 1572.4148585862438,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1572.341700977073 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_median",
            "value": 1574.9400422211907,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1574.862258971935 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_stddev",
            "value": 7.178054824957039,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.162128966247169 ns\nthreads: 1"
          },
          {
            "name": "BM_ParametricEq/2_cv",
            "value": 0.004564987913819905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004555071560969561 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_mean",
            "value": 324.6816891406932,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 324.66733749565435 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_median",
            "value": 326.54632330389575,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 326.5318635329073 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_stddev",
            "value": 5.820234421473493,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.817788871129003 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_cv",
            "value": 0.01792597062334313,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.017919230545348202 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_mean",
            "value": 738.6023511956098,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 738.5650273596726 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_median",
            "value": 735.9418080111329,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 735.9139131351266 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_stddev",
            "value": 11.222188729174674,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.213004355770229 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_cv",
            "value": 0.015193816687705905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.015182149086934259 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_mean",
            "value": 228.96078935371884,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 228.9503655975124 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_median",
            "value": 229.4163372227869,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 229.40838138638205 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_stddev",
            "value": 2.056624737449167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.0580158562532875 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_cv",
            "value": 0.00898243207168504,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008988917099487034 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_mean",
            "value": 3957.7946677642394,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3957.6240486204247 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_median",
            "value": 3917.0505654718595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3916.875297394158 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_stddev",
            "value": 104.65101036549213,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 104.6306586212745 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_cv",
            "value": 0.026441748284180076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.026437745813109093 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_mean",
            "value": 15359.943672804138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15359.175021490097 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_median",
            "value": 15306.536148938085,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15305.941998824588 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_stddev",
            "value": 96.74114413337271,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 96.68697860229945 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_cv",
            "value": 0.006298274667807521,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0062950632743632344 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_mean",
            "value": 62726.61705726916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62723.74026431686 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_median",
            "value": 61994.10035242381,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 61991.22123347888 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_stddev",
            "value": 1819.3960600100331,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1819.0268647019136 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_cv",
            "value": 0.02900516790741212,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.029000612161146046 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_mean",
            "value": 2640.656402397545,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2640.5308305527647 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_median",
            "value": 2628.561691301795,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2628.4574985279223 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_stddev",
            "value": 45.003921331780155,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 44.96328297070591 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_cv",
            "value": 0.017042702447361006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.017028122698076343 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_mean",
            "value": 10412.442438552125,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10411.86548310934 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_median",
            "value": 10465.941366993564,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10465.259625862835 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_stddev",
            "value": 139.53617895094354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 139.6029616289233 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_cv",
            "value": 0.013400907594390155,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.013408064275839364 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_mean",
            "value": 41726.6472014829,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 41724.548103458 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_median",
            "value": 41236.470103342894,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 41234.71047129669 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_stddev",
            "value": 901.7618161515602,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 901.6983919723768 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_cv",
            "value": 0.021611173593633785,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.021610740749943486 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_mean",
            "value": 1598.0431823134704,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1597.9554809386198 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_median",
            "value": 1593.9343363482155,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1593.855943170132 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_stddev",
            "value": 7.9256715217686775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.903776616128482 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_cv",
            "value": 0.004959610359398903,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004946180735577125 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_mean",
            "value": 6314.515046342238,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6314.285898424221 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_median",
            "value": 6306.344337677303,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6306.203178501661 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_stddev",
            "value": 33.125849552155316,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 33.090345799044286 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_cv",
            "value": 0.005245984736602042,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005240552349285013 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_mean",
            "value": 25086.894001507946,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25085.842359190778 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_median",
            "value": 25067.341924831773,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25066.08464658732 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_stddev",
            "value": 51.87052807309907,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51.70392565110537 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_cv",
            "value": 0.0020676345214350246,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0020610799075743394 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_mean",
            "value": 2137.386743770924,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2137.288535292496 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_median",
            "value": 2125.464052881941,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2125.361841287845 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_stddev",
            "value": 23.934762994910578,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23.895610689827375 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_cv",
            "value": 0.011198143276907963,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011180339151801593 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_mean",
            "value": 3311.2021476312098,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3311.0667809222605 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_median",
            "value": 3282.0127863936577,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3281.933912970899 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_stddev",
            "value": 77.35189872924796,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 77.31223279679892 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_cv",
            "value": 0.02336066941264353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.023349644665053976 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_mean",
            "value": 4631.411478112351,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4631.203054046161 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_median",
            "value": 4642.031734402564,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4641.767249391848 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_stddev",
            "value": 71.91496774283625,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 71.92597916081019 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_cv",
            "value": 0.015527656759219119,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.015530733228803332 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_mean",
            "value": 7728.497119992901,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7728.16140570738 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_median",
            "value": 7706.711900364382,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7706.445675591805 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_stddev",
            "value": 44.6893837661495,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 44.70936691634837 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_cv",
            "value": 0.00578241578825749,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005785252735965082 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_mean",
            "value": 15914.915119994233,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15914.376521145754 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_median",
            "value": 15990.884148356892,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15990.29942481893 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_stddev",
            "value": 201.98212363504544,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 201.77943122509092 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_cv",
            "value": 0.012691372973852132,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012679066060613966 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_mean",
            "value": 2049.289648976344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2049.2080293810222 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_median",
            "value": 2062.122107052125,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2062.025429104869 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_stddev",
            "value": 32.54883397437551,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32.54851880059136 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_cv",
            "value": 0.015882983642958537,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.015883462456675452 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_mean",
            "value": 3944.129892695146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3943.9619291904046 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_median",
            "value": 3933.4497044814016,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3933.2912262580126 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_stddev",
            "value": 17.32376838313343,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17.344820260827955 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_cv",
            "value": 0.004392291545777556,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0043978163512314655 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_mean",
            "value": 1093.896367379341,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1093.8563040743327 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_median",
            "value": 1091.5245925200898,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1091.4870530706103 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_stddev",
            "value": 28.754534708815733,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28.74969900682416 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_cv",
            "value": 0.026286342624670445,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.026282884598039923 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_mean",
            "value": 2037.6774344041053,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2037.581471080114 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_median",
            "value": 2038.3965053918587,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2038.3372441035444 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_stddev",
            "value": 15.240133655432412,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.235649867863533 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_cv",
            "value": 0.007479168880274325,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007477320580358034 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_mean",
            "value": 46.63167664439754,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 46.62965656474418 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_median",
            "value": 46.65394411613678,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 46.65230620502959 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_stddev",
            "value": 0.8191441518861697,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.8189790637675601 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_cv",
            "value": 0.017566259908104422,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.017563480499377622 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_mean",
            "value": 124.84438707458787,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 124.75280412744249 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_median",
            "value": 124.53555575670262,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 124.52872682839138 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_stddev",
            "value": 0.7329097946847105,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.853277543510097 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_cv",
            "value": 0.005870586670803517,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.006839746404725482 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_mean",
            "value": 347.7859793408717,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 347.77058967043416 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_median",
            "value": 349.5821219871854,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 349.5688352189028 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_stddev",
            "value": 5.732242594770169,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 5.731608133998238 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_cv",
            "value": 0.01648209800071293,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.016481003006694195 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_mean",
            "value": 139.43186666667043,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 139.42535937499855 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_median",
            "value": 139.3633102964942,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 139.3559070512751 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_stddev",
            "value": 3.285526548968664,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.28574880942149 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_cv",
            "value": 0.023563670396976977,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.02356636428373218 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_mean",
            "value": 265.74923172253096,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 265.73777981294023 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_median",
            "value": 266.36418472329274,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 266.34910093531465 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_stddev",
            "value": 3.4992595177677672,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.497157168219625 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_cv",
            "value": 0.013167524493246126,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.013160180576060223 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_mean",
            "value": 376.61662674607965,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 376.60152420140025 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_median",
            "value": 377.5247818082963,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 377.5104455874059 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_stddev",
            "value": 2.808855608171757,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.8112812788751156 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_cv",
            "value": 0.007458129590400498,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.007464869625359481 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_mean",
            "value": 178.23284432048814,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 178.2251377789052 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_median",
            "value": 177.50807733267618,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 177.5002317444232 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_stddev",
            "value": 1.298300464694408,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.296904666833302 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_cv",
            "value": 0.007284294147042159,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.007276777468070525 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_mean",
            "value": 656.5228107506767,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 656.4931178869247 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_median",
            "value": 653.7556811862925,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 653.7225041705381 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_stddev",
            "value": 9.10993273851936,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 9.116838730313846 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_cv",
            "value": 0.013876033839712202,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.013887180964910196 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_mean",
            "value": 1432.5010131213126,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1432.423870775321 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_median",
            "value": 1432.3991888669239,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1432.3605288271422 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_stddev",
            "value": 33.73601461243889,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 33.73818071095148 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_cv",
            "value": 0.02355042984502373,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.02355321033060569 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_mean",
            "value": 1759.9424025974106,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1759.8514363635925 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_median",
            "value": 1747.446345454485,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1747.3106571429385 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_stddev",
            "value": 36.16045452323381,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 36.14826472558338 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_cv",
            "value": 0.02054638519412136,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.020540520625012007 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_mean",
            "value": 20.201706100010597,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.19998789999136 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_median",
            "value": 20.460583499982476,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.460350500002278 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_stddev",
            "value": 0.4433465089543883,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.4436087210745579 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_cv",
            "value": 0.021945993410633562,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.021960840930738763 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_mean",
            "value": 20.904483699996494,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.903135700018538 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_median",
            "value": 20.900011999970047,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.899764500029505 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_stddev",
            "value": 0.051882777181534515,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.050893155132875526 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_cv",
            "value": 0.0024818970861042225,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.002434713904327301 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_mean",
            "value": 19.792045999986385,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.79180069999984 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_median",
            "value": 19.567834499980563,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 19.567540999958055 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_stddev",
            "value": 0.34322508430959664,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.34323496188126856 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_cv",
            "value": 0.017341566622765165,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.017342280628425653 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_mean",
            "value": 11.841799400008313,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 11.841651399993227 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_median",
            "value": 11.801277000017762,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 11.801132000016423 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_stddev",
            "value": 0.10054296323341208,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.10055295944147194 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_cv",
            "value": 0.0084905139698061,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00849146424303028 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_mean",
            "value": 13.215734799996426,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 13.214976400001888 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_median",
            "value": 13.194135999981427,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 13.193975999968188 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_stddev",
            "value": 0.07019443201467444,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.06996687287162814 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_cv",
            "value": 0.005311428617248995,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.005294513645262216 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_mean",
            "value": 11.978500899999744,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 11.978336400011358 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_median",
            "value": 11.901158000000578,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 11.900981499991303 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_stddev",
            "value": 0.13039020742627522,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.1304015195063566 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_cv",
            "value": 0.010885352726089289,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.010886446594222629 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_mean",
            "value": 1598.362225199248,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1598.269569786558 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_median",
            "value": 1594.4674097251004,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1594.2982522579111 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_stddev",
            "value": 8.36896554551722,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.364848766688734 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/55_cv",
            "value": 0.0052359630461574274,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005233690814626361 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_mean",
            "value": 1672.9008342375837,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1672.8156845274632 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_median",
            "value": 1666.2255435240281,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1666.1181824497412 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_stddev",
            "value": 20.172860150610887,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.185334664601115 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOsc/5000_cv",
            "value": 0.012058610849939932,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012066681853418337 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_mean",
            "value": 5158.010499962787,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5157.671260743008 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_median",
            "value": 5153.069501532429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5152.669807936274 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_stddev",
            "value": 62.102572084813104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.02855874053819 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscMorphSweep_cv",
            "value": 0.012040024363126277,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012026466132624826 ns\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_mean",
            "value": 3904.408711235682,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3904.1733988765727 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_median",
            "value": 3896.2664438197485,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3895.916803370521 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_stddev",
            "value": 20.832182092129763,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 20.790154659958684 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableOscKickSweep2s_cv",
            "value": 0.005335553635094907,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005325110474330126 us\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_mean",
            "value": 33.73224864000009,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 33.7301986600005 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_median",
            "value": 33.70409799999834,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 33.7024471999996 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_stddev",
            "value": 0.8353372368369492,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.8355483831647129 ms\nthreads: 1"
          },
          {
            "name": "BM_WavetableBuild64_cv",
            "value": 0.024763757843477913,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.024771522741001865 ms\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/0_mean",
            "value": 7701.730655075638,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7701.328095363875 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/0_median",
            "value": 7707.081983227986,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7706.863913768995 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/0_stddev",
            "value": 130.33773928603767,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 130.23609687624133 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/0_cv",
            "value": 0.016923175468378883,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.016910862031010235 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/1_mean",
            "value": 2549.773905906969,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2549.6421635294614 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/1_median",
            "value": 2533.5053114764287,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2533.426531090744 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/1_stddev",
            "value": 41.252243750751916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 41.25269161065856 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/1_cv",
            "value": 0.016178784971947642,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01617979660077185 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/2_mean",
            "value": 1604.214940761994,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1604.127739162333 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/2_median",
            "value": 1591.2754623645847,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1591.2295840871245 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/2_stddev",
            "value": 26.048274826372552,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.057121828442586 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverb/2_cv",
            "value": 0.01623739697499623,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01624379480031277 ns\nthreads: 1"
          },
          {
            "name": "BM_PlateReverb_mean",
            "value": 9042.857345965396,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9032.731688756568 ns\nthreads: 1"
          },
          {
            "name": "BM_PlateReverb_median",
            "value": 8991.577881761054,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8990.866308443026 ns\nthreads: 1"
          },
          {
            "name": "BM_PlateReverb_stddev",
            "value": 110.28416352939719,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 98.02523223822725 ns\nthreads: 1"
          },
          {
            "name": "BM_PlateReverb_cv",
            "value": 0.012195720811475819,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010852224511466836 ns\nthreads: 1"
          },
          {
            "name": "BM_ReverbTypeSwitch/0_mean",
            "value": 1605.9366978128833,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1605.8524523949786 ns\nthreads: 1"
          },
          {
            "name": "BM_ReverbTypeSwitch/0_median",
            "value": 1604.70668285278,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1604.6518494783347 ns\nthreads: 1"
          },
          {
            "name": "BM_ReverbTypeSwitch/0_stddev",
            "value": 37.477255060869446,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37.491041981015414 ns\nthreads: 1"
          },
          {
            "name": "BM_ReverbTypeSwitch/0_cv",
            "value": 0.023336695096331957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.023346504795693418 ns\nthreads: 1"
          },
          {
            "name": "BM_ReverbTypeSwitch/1_mean",
            "value": 8274.848973190012,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8274.474915192528 ns\nthreads: 1"
          },
          {
            "name": "BM_ReverbTypeSwitch/1_median",
            "value": 8247.36374247693,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8246.828767706265 ns\nthreads: 1"
          },
          {
            "name": "BM_ReverbTypeSwitch/1_stddev",
            "value": 106.03699513642047,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 106.07102862463486 ns\nthreads: 1"
          },
          {
            "name": "BM_ReverbTypeSwitch/1_cv",
            "value": 0.012814372259841073,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012819064618817185 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/1/8_mean",
            "value": 5849.72816875675,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5849.46671772085 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/1/8_median",
            "value": 5821.394200729095,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5821.2385759417275 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/1/8_stddev",
            "value": 63.31833816333559,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 63.25778038960637 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/1/8_cv",
            "value": 0.010824150513782372,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010814281616128884 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/0/1_mean",
            "value": 25507.99760070428,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25506.287467898444 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/0/1_median",
            "value": 25516.48484848366,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25515.03540245036 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/0/1_stddev",
            "value": 228.9262166750415,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 228.3733359215621 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/0/1_cv",
            "value": 0.008974683950445442,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00895360942704762 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/0/8_mean",
            "value": 25291.35164732234,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25289.823480643743 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/0/8_median",
            "value": 25311.598803258126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25309.736969218713 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/0/8_stddev",
            "value": 92.55242056711946,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 92.25515504540172 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/0/8_cv",
            "value": 0.0036594493587264725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0036479161317994856 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/2/8_mean",
            "value": 25578.43511010119,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25576.830706021905 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/2/8_median",
            "value": 25257.643889427516,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25256.72562799431 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/2/8_stddev",
            "value": 727.3886175744667,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 726.7004501937697 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/2/8_cv",
            "value": 0.028437573074484662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.028412451040021647 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/3/8_mean",
            "value": 56745.42042539009,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 56740.62592842806 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/3/8_median",
            "value": 56462.47830857886,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 56454.66677920967 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/3/8_stddev",
            "value": 1024.3958324406601,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1023.6802392639054 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb/3/8_cv",
            "value": 0.018052484672090047,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.018041398425092513 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb44k/0_mean",
            "value": 26413.104247047013,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26411.47935188749 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb44k/0_median",
            "value": 26039.22619138287,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26037.318299656723 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb44k/0_stddev",
            "value": 607.7167514643814,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 608.3189898411691 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb44k/0_cv",
            "value": 0.023008153293164104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.023032370952659104 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb44k/3_mean",
            "value": 58152.326351769196,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58147.534079141216 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb44k/3_median",
            "value": 58255.99388854598,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58252.96871764077 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb44k/3_stddev",
            "value": 986.3643044057899,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 985.8758520184535 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverb44k/3_cv",
            "value": 0.016961734229498822,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.016954731918238104 ns\nthreads: 1"
          },
          {
            "name": "BM_BandLimit_mean",
            "value": 426.45247879871096,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 426.4324008385453 ns\nthreads: 1"
          },
          {
            "name": "BM_BandLimit_median",
            "value": 424.4569432775347,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 424.4373937944406 ns\nthreads: 1"
          },
          {
            "name": "BM_BandLimit_stddev",
            "value": 4.1765831014217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.174876415361332 ns\nthreads: 1"
          },
          {
            "name": "BM_BandLimit_cv",
            "value": 0.009793783150673353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009790242034028772 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverbRamping_mean",
            "value": 1879.8507502473622,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1879.7403780361958 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverbRamping_median",
            "value": 1882.3964368655822,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1882.2816778883712 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverbRamping_stddev",
            "value": 29.339850373515247,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29.331837013998904 ns\nthreads: 1"
          },
          {
            "name": "BM_FdnReverbRamping_cv",
            "value": 0.015607542444342742,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.015604195854239451 ns\nthreads: 1"
          },
          {
            "name": "BM_PlateReverbRamping_mean",
            "value": 9236.637361259593,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9236.09085424783 ns\nthreads: 1"
          },
          {
            "name": "BM_PlateReverbRamping_median",
            "value": 9195.955224464295,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9195.450615027159 ns\nthreads: 1"
          },
          {
            "name": "BM_PlateReverbRamping_stddev",
            "value": 97.94439405320911,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 97.85480361984187 ns\nthreads: 1"
          },
          {
            "name": "BM_PlateReverbRamping_cv",
            "value": 0.010603901638924202,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010594829042293022 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverbRamping/0_mean",
            "value": 27819.159958189546,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27817.197483315464 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverbRamping/0_median",
            "value": 27819.409745113982,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27818.56512824635 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverbRamping/0_stddev",
            "value": 206.12268075078993,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 205.8924352907744 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverbRamping/0_cv",
            "value": 0.007409378322730785,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00740162395634093 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverbRamping/3_mean",
            "value": 58701.009392452965,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58696.33987138508 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverbRamping/3_median",
            "value": 58621.584955149876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58614.30182771337 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverbRamping/3_stddev",
            "value": 525.0892852296453,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 526.7690026198296 ns\nthreads: 1"
          },
          {
            "name": "BM_DistortedReverbRamping/3_cv",
            "value": 0.008945149166330258,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008974477859677135 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/0_mean",
            "value": 17609.759942075812,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17608.782922201954 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/0_median",
            "value": 17541.357510238002,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17539.964221513375 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/0_stddev",
            "value": 427.5751595546859,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 427.62307618105854 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/0_cv",
            "value": 0.024280578551957473,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.02428464693274695 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/2_mean",
            "value": 17579.82716104576,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17578.480008935312 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/2_median",
            "value": 17504.358697540527,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17502.88506688615 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/2_stddev",
            "value": 317.4214324204996,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 317.54040871756007 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/2_cv",
            "value": 0.01805600416390085,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.018064156204413078 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/3_mean",
            "value": 29164.41060316718,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29162.64090156655 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/3_median",
            "value": 28950.499214736144,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28948.79443100193 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/3_stddev",
            "value": 628.4242735685732,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 628.1419030112373 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverb/3_cv",
            "value": 0.021547641820003998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.02153926680136486 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverbDriveGliding/0_mean",
            "value": 21598.44503252637,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21597.017905640936 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverbDriveGliding/0_median",
            "value": 21450.11030758365,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21449.560474957783 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverbDriveGliding/0_stddev",
            "value": 233.87082156668967,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 233.67605961203282 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverbDriveGliding/0_cv",
            "value": 0.010828132359273542,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010819829878040652 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverbDriveGliding/3_mean",
            "value": 36076.56251149439,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36074.404689895455 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverbDriveGliding/3_median",
            "value": 36279.304740977626,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36275.72504342529 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverbDriveGliding/3_stddev",
            "value": 478.5659980145655,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 479.11092913954354 ns\nthreads: 1"
          },
          {
            "name": "BM_GatedReverbDriveGliding/3_cv",
            "value": 0.01326528817323128,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.013281187403038252 ns\nthreads: 1"
          }
        ]
      }
    ]
  }
}